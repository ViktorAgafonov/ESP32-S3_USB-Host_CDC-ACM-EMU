// =============================================================
//  Scanner Emulator (ESP32-S3 as USB CDC-ACM device)
//
//  Логика:
//   - Ждёт команды от host по CDC.
//   - '+'  -> "сканирование":
//        * каждый 5-й скан           -> "NG!\r\n" (имитация ошибки);
//        * каждый 10-й скан          -> молчание ~300мс (host должен
//          по таймауту прислать '-');
//        * иначе                     -> 8 случайных цифр + "\r\n",
//          отправляется чанками со случайной паузой 0..100мс между ними.
//   - '-'  -> отмена текущей выдачи (используется host-ом как abort).
// =============================================================

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_random.h"

#include "tinyusb.h"
#include "tinyusb_default_config.h"
#include "tinyusb_cdc_acm.h"

#define TAG "SCAN_EMU"

// очередь команд ('+' / '-') от CDC-RX callback к задаче-эмулятору
static QueueHandle_t cmd_q = NULL;

// ---------------- CDC callbacks ----------------

// RX callback: читаем все принятые байты и вычленяем команды '+' / '-'
static void cdc_rx_cb(int itf, cdcacm_event_t *event)
{
    (void)event;
    uint8_t buf[64];
    size_t rx_size = 0;
    while (tinyusb_cdcacm_read(itf, buf, sizeof(buf), &rx_size) == ESP_OK && rx_size > 0) {
        for (size_t i = 0; i < rx_size; i++) {
            char c = (char)buf[i];
            if (c == '+' || c == '-') {
                xQueueSend(cmd_q, &c, 0);
            }
        }
        rx_size = 0;
    }
}

// отправка строки в CDC (с flush)
static void cdc_write(const void *data, size_t len)
{
    tinyusb_cdcacm_write_queue(TINYUSB_CDC_ACM_0, (const uint8_t *)data, len);
    tinyusb_cdcacm_write_flush(TINYUSB_CDC_ACM_0, pdMS_TO_TICKS(50));
}

// ---------------- Эмуляция сканера ----------------

// быстрая проверка: пришла ли команда '-' за время wait_ms; возвращает true если да
static bool wait_abort(uint32_t wait_ms)
{
    char c;
    if (xQueueReceive(cmd_q, &c, pdMS_TO_TICKS(wait_ms)) == pdTRUE) {
        if (c == '-') {
            return true;
        }
        // '+' пришёл во время передачи — игнорируем (продолжаем текущий скан)
    }
    return false;
}

static void send_barcode_chunked(const char *barcode, size_t len)
{
    size_t sent = 0;
    while (sent < len) {
        // чанк 1..3 байта
        size_t chunk = 1 + (esp_random() % 3);
        if (sent + chunk > len) {
            chunk = len - sent;
        }
        cdc_write(barcode + sent, chunk);
        sent += chunk;
        // случайная задержка 0..100 мс между чанками
        uint32_t delay = esp_random() % 100;
        if (wait_abort(delay)) {
            return; // abort от host-а
        }
    }
}

static void scan_task(void *arg)
{
    uint32_t scan_cnt = 0;
    char cmd;

    while (1) {
        if (xQueueReceive(cmd_q, &cmd, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (cmd != '+') {
            // одиночный '-' без активной передачи — игнорируем
            continue;
        }

        scan_cnt++;
        ESP_LOGI(TAG, "scan #%lu", (unsigned long)scan_cnt);

        if (scan_cnt % 10 == 0) {
            // случай 3: молчание, ждём пока host пришлёт '-' по таймауту
            ESP_LOGI(TAG, "  -> silent (waiting for host '-')");
            (void)wait_abort(300);
        } else if (scan_cnt % 5 == 0) {
            // случай 2: имитация ошибки чтения
            uint32_t delay = 20 + (esp_random() % 50); // 20..70 мс
            if (!wait_abort(delay)) {
                cdc_write("NG!\r\n", 5);
                ESP_LOGI(TAG, "  -> NG!");
            }
        } else {
            // случай 1: 8 случайных цифр, чанками
            char barcode[11];
            for (int i = 0; i < 8; i++) {
                barcode[i] = '0' + (esp_random() % 10);
            }
            barcode[8]  = '\r';
            barcode[9]  = '\n';
            barcode[10] = 0;
            ESP_LOGI(TAG, "  -> %.8s", barcode);
            send_barcode_chunked(barcode, 10);
        }
    }
}

// ---------------- TinyUSB init ----------------

void app_main(void)
{
    ESP_LOGI(TAG, "Scanner emulator starting...");

    cmd_q = xQueueCreate(16, sizeof(char));

    // установка драйвера TinyUSB с дескрипторами по умолчанию (из Kconfig)
    // TINYUSB_DEFAULT_CONFIG инициализирует task (size/priority/affinity),
    // phy и пр. — в новых версиях esp_tinyusb нулевой task.size недопустим.
    const tinyusb_config_t tusb_cfg = TINYUSB_DEFAULT_CONFIG();
    ESP_ERROR_CHECK(tinyusb_driver_install(&tusb_cfg));

    // инициализация CDC-ACM интерфейса (API v2)
    tinyusb_config_cdcacm_t acm_cfg = {
        .cdc_port = TINYUSB_CDC_ACM_0,
        .callback_rx = &cdc_rx_cb,
        .callback_rx_wanted_char = NULL,
        .callback_line_state_changed = NULL,
        .callback_line_coding_changed = NULL,
    };
    ESP_ERROR_CHECK(tinyusb_cdcacm_init(&acm_cfg));

    xTaskCreate(scan_task, "scan", 4096, NULL, 5, NULL);

    ESP_LOGI(TAG, "Scanner emulator ready. Waiting for '+' commands from host.");
}
