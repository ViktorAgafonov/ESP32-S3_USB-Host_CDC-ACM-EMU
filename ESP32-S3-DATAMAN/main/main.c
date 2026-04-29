#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/stream_buffer.h"
#include "driver/gpio.h"
#include "esp_log.h"

#include "usb/usb_host.h"
#include "usb/cdc_acm_host.h"
#include "usb/usb_helpers.h"

#include "led_strip.h"

#define TAG "BARCODE_CTRL"

// --- GPIO ---
#define SENSOR_GPIO     4   // вход от датчика упаковки
#define ALARM_GPIO      5   // выход на индикатор
#define RGB_LED_GPIO    48  // адресный WS2812 (GRB) — встроенный на ESP32-S3-DevKitC-1

// --- Тайминги ---
#define READ_IDLE_TIMEOUT_MS 200
#define POLL_DELAY_MS   10

// буфер приёма (наполняется в callback)
#define RX_STREAM_SIZE  512

static cdc_acm_dev_hdl_t cdc_dev = NULL;
static StreamBufferHandle_t rx_stream = NULL;
static led_strip_handle_t rgb_led = NULL;

// ---------------- RGB LED ----------------

// установка цвета встроенного WS2812; r/g/b 0..255
static void led_set(uint8_t r, uint8_t g, uint8_t b)
{
    if (rgb_led == NULL) return;
    led_strip_set_pixel(rgb_led, 0, r, g, b);
    led_strip_refresh(rgb_led);
}

static inline void led_off(void)   { led_set(0,  0,  0); }
static inline void led_green(void) { led_set(0, 32,  0); }  // SCAN_OK
static inline void led_red(void)   { led_set(32, 0,  0); }  // SCAN_NG / TIMEOUT

static void led_init(void)
{
    led_strip_config_t strip_cfg = {
        .strip_gpio_num = RGB_LED_GPIO,
        .max_leds = 1,
        .led_model = LED_MODEL_WS2812,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
        .flags = { .invert_out = false },
    };
    led_strip_rmt_config_t rmt_cfg = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
        .flags = { .with_dma = false },
    };
    if (led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &rgb_led) != ESP_OK) {
        ESP_LOGW(TAG, "RGB LED init failed (GPIO%d)", RGB_LED_GPIO);
        rgb_led = NULL;
        return;
    }
    led_off();
}

// ---------------- USB host event task ----------------

static void usb_lib_task(void *arg)
{
    while (1) {
        uint32_t event_flags;
        usb_host_lib_handle_events(portMAX_DELAY, &event_flags);
        if (event_flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) {
            usb_host_device_free_all();
        }
    }
}

// ---------------- CDC callbacks ----------------

// приём байтов от сканера
static bool on_rx_data(const uint8_t *data, size_t data_len, void *user_arg)
{
    if (rx_stream) {
        xStreamBufferSend(rx_stream, data, data_len, 0);
    }
    return true;
}

// логгер дескрипторов всех подключаемых USB-устройств
static void on_new_usb_dev(usb_device_handle_t usb_dev)
{
    const usb_device_desc_t *dev_desc = NULL;
    if (usb_host_get_device_descriptor(usb_dev, &dev_desc) != ESP_OK || !dev_desc) {
        ESP_LOGW(TAG, "USB: не удалось получить device descriptor");
        return;
    }

    ESP_LOGI(TAG, "USB device: VID=0x%04X PID=0x%04X class=0x%02X subclass=0x%02X protocol=0x%02X",
             dev_desc->idVendor, dev_desc->idProduct,
             dev_desc->bDeviceClass, dev_desc->bDeviceSubClass, dev_desc->bDeviceProtocol);

    // перечисление интерфейсов из активной конфигурации
    const usb_config_desc_t *cfg_desc = NULL;
    if (usb_host_get_active_config_descriptor(usb_dev, &cfg_desc) != ESP_OK || !cfg_desc) {
        return;
    }

    int offset = 0;
    const usb_standard_desc_t *d = (const usb_standard_desc_t *)cfg_desc;
    while ((d = usb_parse_next_descriptor_of_type(d, cfg_desc->wTotalLength,
                                                  USB_B_DESCRIPTOR_TYPE_INTERFACE, &offset)) != NULL) {
        const usb_intf_desc_t *intf = (const usb_intf_desc_t *)d;
        ESP_LOGI(TAG, "  IF#%d alt=%d EPs=%d class=0x%02X subclass=0x%02X protocol=0x%02X",
                 intf->bInterfaceNumber, intf->bAlternateSetting, intf->bNumEndpoints,
                 intf->bInterfaceClass, intf->bInterfaceSubClass, intf->bInterfaceProtocol);
    }

    // подсказка по режиму
    if (dev_desc->bDeviceClass == 0x00) {
        ESP_LOGI(TAG, "⇒ класс у интерфейса: 0x03=HID, 0x02=CDC, 0x0A=CDC-Data, 0x08=MSC");
    } else if (dev_desc->bDeviceClass == 0x02) {
        ESP_LOGI(TAG, "⇒ устройство заявлено как CDC");
    } else if (dev_desc->bDeviceClass == 0x03) {
        ESP_LOGI(TAG, "⇒ устройство HID (клавиатура?) — CDC-открытие невозможно");
    }
}

// события устройства (отключение и т.п.)
static void on_cdc_event(const cdc_acm_host_dev_event_data_t *event, void *user_ctx)
{
    switch (event->type) {
    case CDC_ACM_HOST_ERROR:
        ESP_LOGE(TAG, "CDC error %d", event->data.error);
        break;
    case CDC_ACM_HOST_DEVICE_DISCONNECTED:
        ESP_LOGW(TAG, "Scanner disconnected");
        cdc_acm_host_close(event->data.cdc_hdl);
        cdc_dev = NULL;
        break;
    default:
        break;
    }
}

// ---------------- USB INIT ----------------

static void usb_init(void)
{
    usb_host_config_t host_config = {
        .intr_flags = ESP_INTR_FLAG_LEVEL1,
    };
    ESP_ERROR_CHECK(usb_host_install(&host_config));

    // таск обработки событий USB host
    xTaskCreate(usb_lib_task, "usb_lib", 4096, NULL, 10, NULL);

    // драйвер CDC-ACM + callback на любое новое USB-устройство
    cdc_acm_host_driver_config_t drv_cfg = {
        .driver_task_stack_size = 4096,
        .driver_task_priority = 5,
        .xCoreID = 0,
        .new_dev_cb = on_new_usb_dev,
    };
    ESP_ERROR_CHECK(cdc_acm_host_install(&drv_cfg));
}

// Ожидание подключения сканера
static void wait_for_scanner(void)
{
    cdc_acm_host_device_config_t dev_config = {
        .connection_timeout_ms = 5000,
        .out_buffer_size = 64,
        .in_buffer_size = 64,
        .event_cb = on_cdc_event,
        .data_cb  = on_rx_data,
        .user_arg = NULL,
    };

    while (cdc_dev == NULL) {
        // любой VID/PID, interface 0
        esp_err_t err = cdc_acm_host_open(CDC_HOST_ANY_VID, CDC_HOST_ANY_PID, 0,
                                          &dev_config, &cdc_dev);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "Scanner connected");
        } else {
            ESP_LOGI(TAG, "Waiting for scanner...");
            vTaskDelay(pdMS_TO_TICKS(500));
        }
    }
}

// ---------------- GPIO INIT ----------------

static void io_init(void)
{
    // датчик (вход)
    gpio_config_t in_conf = {
        .pin_bit_mask = (1ULL << SENSOR_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&in_conf);

    // индикатор (выход)
    gpio_config_t out_conf = {
        .pin_bit_mask = (1ULL << ALARM_GPIO),
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&out_conf);

    gpio_set_level(ALARM_GPIO, 0);
}

// ---------------- СКАНИРОВАНИЕ ----------------

// результат чтения штрихкода
typedef enum {
    SCAN_OK,       // получена строка с кодом
    SCAN_NG,       // сканер явно ответил "NG!"
    SCAN_TIMEOUT,  // нет ответа в пределах таймаута
} scan_result_t;

// отправка команды сканеру (строка с \r)
static void send_cmd(const char *cmd)
{
    if (cdc_dev == NULL) return;
    esp_err_t err = cdc_acm_host_data_tx_blocking(
        cdc_dev, (const uint8_t *)cmd, strlen(cmd), 500);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "TX '%s' err=%d", cmd, err);
    }
}

static inline void trigger_scan(void) { send_cmd("+\r"); }
static inline void abort_scan(void)   { send_cmd("-\r"); }

// trim хвостовых \r \n
static void rtrim_crlf(char *s, size_t *plen)
{
    while (*plen > 0 && (s[*plen - 1] == '\r' || s[*plen - 1] == '\n')) {
        s[--(*plen)] = 0;
    }
}

// Чтение ответа из stream buffer (наполняется в on_rx_data).
// Завершение: либо \n, либо неактивность > READ_IDLE_TIMEOUT_MS.
static scan_result_t read_barcode(char *out_buf, size_t max_len)
{
    size_t total = 0;
    int idle_ms = 0;
    const TickType_t step = pdMS_TO_TICKS(20);

    while (idle_ms < READ_IDLE_TIMEOUT_MS) {
        uint8_t chunk[64];
        size_t len = xStreamBufferReceive(rx_stream, chunk, sizeof(chunk), step);
        if (len > 0) {
            idle_ms = 0; // была активность — сбрасываем таймер
            if (total + len < max_len) {
                memcpy(out_buf + total, chunk, len);
                total += len;
                out_buf[total] = 0;
            }
            // конец строки?
            if (total > 0 && out_buf[total - 1] == '\n') {
                rtrim_crlf(out_buf, &total);
                if (strcmp(out_buf, "NG!") == 0) {
                    return SCAN_NG;
                }
                return SCAN_OK;
            }
        } else {
            idle_ms += 20;
        }
    }

    // таймаут неактивности — сигналим сканеру "отмена"
    abort_scan();
    // если что-то частично пришло — считаем это таймаутом, но возвращаем для лога
    rtrim_crlf(out_buf, &total);
    return SCAN_TIMEOUT;
}

// ---------------- ОСНОВНАЯ ЛОГИКА ----------------

void app_main(void)
{
    ESP_LOGI(TAG, "System start");

    rx_stream = xStreamBufferCreate(RX_STREAM_SIZE, 1);

    usb_init();
    io_init();
    led_init();
    wait_for_scanner();

    int last_sensor = 1;

    while (1) {
        // автопереподключение при отвале сканера (напр. reset emu-платы)
        if (cdc_dev == NULL) {
            ESP_LOGW(TAG, "Scanner lost, reconnecting...");
            led_off();
            gpio_set_level(ALARM_GPIO, 0);
            wait_for_scanner();
            last_sensor = 1; // сброс, чтобы не словить ложный фронт
        }

        int sensor = gpio_get_level(SENSOR_GPIO);

        // фронт сигнала (упаковка появилась)
        if (sensor == 0 && last_sensor == 1) {
            ESP_LOGI(TAG, "Package detected");

            gpio_set_level(ALARM_GPIO, 0); // сброс тревоги
            led_off();                     // гасим RGB до результата

            // очищаем буфер от возможных остатков
            xStreamBufferReset(rx_stream);

            trigger_scan();

            char barcode[128] = {0};

            scan_result_t res = read_barcode(barcode, sizeof(barcode));
            switch (res) {
            case SCAN_OK:
                ESP_LOGI(TAG, "OK: %s", barcode);
                led_green();
                break;
            case SCAN_NG:
                ESP_LOGW(TAG, "NG! -> ALARM");
                gpio_set_level(ALARM_GPIO, 1);
                led_red();
                break;
            case SCAN_TIMEOUT:
                ESP_LOGW(TAG, "TIMEOUT (partial='%s') -> ALARM", barcode);
                gpio_set_level(ALARM_GPIO, 1);
                led_red();
                break;
            }
        }

        last_sensor = sensor;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}