# Прошивка 3.2.36: ESP32-C3 + ST7735 160x128

Плата и дисплей уже выбраны в файле `monitor_elehant_v3_2_36.ino`: `BOARD_TYPE 1`, `DISPLAY_TYPE 2`.

## Подключение (как в 3.2.34 и 3.2.35)

| Дисплей | ESP32-C3 |
|---|---|
| SCK | GPIO2 |
| SDA | GPIO3 |
| RES | GPIO10 |
| RS (DC) | GPIO6 |
| CS | GPIO7 |
| VCC / GND | 3.3V / GND |

Кнопки: UP на GPIO1, DOWN на GPIO5, второй вывод на GND.

## Прошивка через Arduino IDE

1. Установите ядро esp32 версии 3.x и библиотеки: NimBLE-Arduino, Adafruit GFX Library, Adafruit ST7735 and ST7789 Library.
2. Откройте папку под именем `monitor_elehant_v3_2_36` с этими файлами: Arduino IDE требует, чтобы имя папки совпадало с именем файла `.ino`.
3. Выберите плату ESP32C3 Dev Module.
4. **Оставьте тот же Partition Scheme, что и при прошлой прошивке, и Erase All Flash Before Sketch Upload: Disabled.** Иначе пропадёт история, а при полном стирании и настройки со списком счётчиков. Прошивка занимает около 1,74 МБ, поэтому схема Default 4MB (1,2 МБ под программу) не подходит. Для новой платы выберите Minimal SPIFFS (1,9 МБ).
5. Загрузите скетч.

## Прошивка готовым файлом

Подходит для платы, на которой уже работает версия 3.2.34 или 3.2.35: таблица разделов, настройки и история остаются на месте. Нужен файл `monitor_elehant_v3_2_36.ino.bin` из артефакта `esp32-c3-st7735` проверки Monitor firmware:

```
esptool --chip esp32c3 write_flash 0x10000 monitor_elehant_v3_2_36.ino.bin
```

Файл `merged.bin` для обновления не берите: он записывается с нулевого адреса и стирает настройки.

## Если картинка смещена или цвета неверные

Поменяйте `ST7735_INIT` в `monitor_profile.h`. Поворот задаёт `TFT_ROTATION`.

Шрифт экрана: Roboto Condensed, лицензия в `FONT_LICENSE_OFL.txt`.
