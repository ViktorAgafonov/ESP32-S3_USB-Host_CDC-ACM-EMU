# ESP32-S3 Barcode Scanner System

Два проекта ESP-IDF на одной рабочей станции:

- **`ESP32-S3-DATAMAN`** (`barcode_detector`) — хост. Работает в роли USB-Host, читает штрихкоды со сканера (CDC-ACM), управляет индикацией (ALARM GPIO + WS2812).
- **`ESP32-S3-SCANNER-EMU`** (`scanner_emu`) — эмулятор сканера. Поднимает USB CDC-ACM (TinyUSB), отвечает на команды `+` / `-`.

Связка: host OTG ↔ emu OTG (один USB-кабель между платами). Логи и прошивка — через UART-разъёмы плат (CP210x/CH343), каждый отдельным кабелем в ПК.

---

## 1. Подготовка среды на новой машине

1. **ESP-IDF v6.0.1**. Установщик: https://dl.espressif.com/dl/esp-idf/
   - Установить в `C:\esp\v6.0.1\esp-idf` (дефолтный путь, совпадает с `env.cmd`).
   - При установке выбрать target `esp32s3`.
2. **Драйверы USB-UART моста** для плат (CP210x / CH343 / FTDI) — если Windows не распознаёт.
3. **Git** (опционально, для клонирования проекта).
4. Клонировать репозиторий в `D:\Project\ESP-IDF\` (или любой путь без пробелов).
5. Открыть PowerShell в корне проекта, проверить порты:
   ```powershell
   mode
   ```
   Запомнить COM-номера плат.
6. Если COM-порты отличаются от дефолтных — отредактировать `env.cmd` (см. ниже) или передавать порты аргументами скриптов.
7. Собрать проекты:
   ```cmd
   build_host.cmd
   build_emu.cmd
   ```
   Первая сборка скачивает managed_components (нужен интернет) — занимает несколько минут.
8. Прошить:
   ```cmd
   flash_host.cmd
   flash_emu.cmd
   ```

Если `export.ps1` ругается на ExecutionPolicy — один раз в PowerShell:
```powershell
Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
```

---

## 2. Физическое подключение

Каждая плата имеет **два USB-разъёма**:

- **DEV** (через CP210x/CH343) — к ПК, для прошивки и логов.
- **HOST / OTG** (встроенный USB-PHY) — участвует в связке host↔emu.

```
  ПК ── USB ── [host DEV]  host  [host HOST] ──┐
                                                │  OTG-кабель
  ПК ── USB ── [emu  DEV]  emu   [emu  HOST] ──┘
```

OTG-кабель между HOST-разъёмами плат **не идёт в ПК**. Если `COM`-порт эмулятора появляется в диспетчере устройств как `VID=0x303A PID=0x4001` — это ошибка подключения (OTG emu попал в ПК вместо host-платы).

---

## 3. Скрипты в корне

Все скрипты подтягивают общий `env.cmd` и работают из любого места.

### `env.cmd`
Общие переменные. Редактируется при переезде на другую машину.

| Переменная | Дефолт | Назначение |
|---|---|---|
| `IDF_DIR` | `C:\esp\v6.0.1\esp-idf` | Путь к установке ESP-IDF |
| `PORT_HOST` | `COM14` | UART host-платы |
| `PORT_EMU` | `COM15` | UART emu-платы |

Любую переменную можно переопределить до вызова скрипта:
```cmd
set IDF_DIR=C:\esp\v5.4\esp-idf
build_host.cmd
```

### Сборка

| Скрипт | Что делает |
|---|---|
| `build_host.cmd` | Сборка `ESP32-S3-DATAMAN` (barcode_detector) |
| `build_emu.cmd`  | Сборка `ESP32-S3-SCANNER-EMU` (scanner_emu) |

Аргументов нет. При первой сборке выставляет target `esp32s3`.

### Прошивка

| Скрипт | Аргументы | Описание |
|---|---|---|
| `flash_host.cmd` | `[COM-порт]` | Прошивка host + запуск монитора |
| `flash_emu.cmd`  | `[COM-порт]` | Прошивка emu + запуск монитора |

Примеры:
```cmd
flash_host.cmd              :: порт из env.cmd (PORT_HOST)
flash_host.cmd COM7         :: явно указанный порт
```

### Монитор

| Скрипт | Аргументы | Описание |
|---|---|---|
| `monitor_host.cmd` | `[COM-порт]` | Открыть монитор логов host |
| `monitor_emu.cmd`  | `[COM-порт]` | Открыть монитор логов emu |
| `monitors.cmd`     | `[COM-host] [COM-emu]` | Открыть **оба** монитора в отдельных окнах |

Примеры:
```cmd
monitor_host.cmd            :: PORT_HOST из env.cmd
monitor_emu.cmd COM18       :: явно
monitors.cmd COM14 COM18    :: два окна сразу
```

Выход из монитора: **Ctrl+]**.

### Конфигурация (menuconfig)

| Скрипт | Описание |
|---|---|
| `menuconfig_host.cmd` | `idf.py menuconfig` для host |
| `menuconfig_emu.cmd`  | `idf.py menuconfig` для emu |

Аргументов нет. Сохранение — `Q` → `Y`.

---

## 4. Типичные проблемы

| Симптом | Причина | Решение |
|---|---|---|
| `could not open port 'COMxx'` | Порт занят другим приложением (монитор, PuTTY) | Закрыть, повторить |
| `Failed to connect to ESP32-S3` при прошивке | Плата не в bootloader | Зажать BOOT, нажать RESET, отпустить BOOT, повторить flash |
| `Chip is ESP32-S3 but expected esp32` | `build/` от другого таргета | `rmdir /s /q build` в папке проекта + пересобрать |
| `Checksum mismatch` в мониторе | Прошит старый бинарь | Перепрошить |
| Host не видит сканер после reset emu | — | В актуальной версии host сам переподключается (`Scanner lost, reconnecting...`) |
| COM-порт эмулятора = `VID=0x303A` | OTG-кабель emu воткнут в ПК | Переткнуть OTG в host-плату; логи смотреть через DEV-разъём |

---

## 5. Распиновка

### Host (`ESP32-S3-DATAMAN`)

| Сигнал | GPIO | Режим | Назначение |
|---|---|---|---|
| `SENSOR_GPIO` | **4** | вход, pull-up | Датчик упаковки. Активный уровень — **0** (замыкание на GND). Фронт 1→0 = триггер сканирования. |
| `ALARM_GPIO` | **5** | выход | Индикатор брака. **1** = ALARM (NG или TIMEOUT), **0** = норма. |
| `RGB_LED_GPIO` | **48** | WS2812 (GRB) | Встроенный RGB: зелёный = OK, красный = NG/TIMEOUT, выкл = ожидание. |
| USB-OTG D+/D- | **19 / 20** | USB-PHY | Связь с эмулятором (HOST-разъём платы). |
| Console UART | **43 / 44** | UART0 | Логи `ESP_LOGI` через DEV-разъём (CP210x/CH343). |

Пины задаются в `@d:\Project\ESP-IDF\ESP32-S3-DATAMAN\main\main.c:17-20`.

### Emu (`ESP32-S3-SCANNER-EMU`)

| Сигнал | GPIO | Назначение |
|---|---|---|
| USB-OTG D+/D- | **19 / 20** | USB-PHY, TinyUSB CDC-ACM (HOST-разъём платы) |
| Console UART | **43 / 44** | Логи через DEV-разъём |

GPIO для своих нужд эмулятор не использует.

---

## 6. Ключевые параметры sdkconfig

Заданы в `sdkconfig.defaults` обоих проектов, при первой сборке переносятся в `sdkconfig`. Менять — через `menuconfig_host.cmd` / `menuconfig_emu.cmd`.

### Общие (оба проекта)

| Параметр | Значение | Где | Смысл |
|---|---|---|---|
| `CONFIG_IDF_TARGET` | `"esp32s3"` | — | Целевой чип |
| `CONFIG_USB_OTG_SUPPORTED` | `y` | Component config → ESP System → **USB-OTG support** | Включает USB-PHY (нужно и для host, и для TinyUSB) |
| `CONFIG_PARTITION_TABLE_SINGLE_APP_LARGE` | `y` | Partition Table | Увеличенный раздел `factory` (USB-стек крупный) |
| `CONFIG_ESPTOOLPY_FLASHSIZE_4MB` | `y` | Serial flasher config → Flash size | Размер флэш 4 МБ |
| `CONFIG_FREERTOS_HZ` | `1000` | Component config → FreeRTOS | Тик 1 мс для точных задержек |

### Только emu (TinyUSB device)

| Параметр | Значение | Смысл |
|---|---|---|
| `CONFIG_TINYUSB` | `y` | Включает TinyUSB стек |
| `CONFIG_TINYUSB_CDC_ENABLED` | `y` | Класс CDC-ACM |
| `CONFIG_TINYUSB_CDC_COUNT` | `1` | Один CDC-интерфейс |

VID/PID эмулятора по умолчанию — `0x303A / 0x4001` (Espressif test). Можно переопределить через `tinyusb_config_t.descriptor` или через menuconfig → Component config → TinyUSB Stack → Descriptor configuration.

### Только host

Дополнительных USB-специфичных параметров нет — `usb_host_cdc_acm` компонент использует стандартные настройки USB-host стека IDF.

---

## 7. Структура репозитория

```
ESP-IDF/
├── .gitignore
├── README.md
├── env.cmd                     # общие переменные (IDF_DIR, PORT_HOST, PORT_EMU)
├── build_host.cmd              # сборка host
├── build_emu.cmd               # сборка emu
├── flash_host.cmd              # прошивка host + монитор
├── flash_emu.cmd               # прошивка emu + монитор
├── monitor_host.cmd            # монитор host
├── monitor_emu.cmd             # монитор emu
├── monitors.cmd                # оба монитора в отдельных окнах
├── menuconfig_host.cmd         # idf.py menuconfig для host
├── menuconfig_emu.cmd          # idf.py menuconfig для emu
│
├── ESP32-S3-DATAMAN/           # host (barcode_detector)
│   ├── CMakeLists.txt
│   ├── sdkconfig.defaults
│   └── main/
│       ├── CMakeLists.txt
│       ├── idf_component.yml   # usb_host_cdc_acm, led_strip
│       └── main.c
│
└── ESP32-S3-SCANNER-EMU/       # emu (scanner_emu, TinyUSB CDC)
    ├── CMakeLists.txt
    ├── sdkconfig.defaults
    └── main/
        ├── CMakeLists.txt
        ├── idf_component.yml   # esp_tinyusb
        └── main.c
```

При первой сборке (`build_host.cmd` / `build_emu.cmd`) автоматически создаются:

- `build/` — артефакты сборки
- `managed_components/` — тянутся из Component Registry согласно `idf_component.yml`
- `sdkconfig` — генерируется из `sdkconfig.defaults`
- `dependencies.lock` — фиксирует версии managed-компонентов

Все эти файлы в `.gitignore` и коммитить их не нужно.
