# Hardware — ESP32-S3 WS28P

บอร์ดเป้าหมาย: **Waveshare ESP32-S3-Touch-LCD-2.8** (SKU 27690) ซึ่งใน workshop เรียกว่า `ws28p`
ข้อมูลขาและชิปทั้งหมดอ้างอิงจาก board HAL ของ workshop
([`third_party/firmware-esp32-s3-workshop/ports/boards/ws28p/`](../third_party/firmware-esp32-s3-workshop/ports/boards/ws28p/))

## อุปกรณ์บนบอร์ดที่เกมใช้

| ส่วน | ชิป / อุปกรณ์ | การเชื่อมต่อ | ใช้ในเกมเป็น |
|---|---|---|---|
| MCU | ESP32-S3 (Xtensa LX7 dual-core, 240 MHz) + Octal PSRAM | — | core 0 = IMU, core 1 = เกม/เสียง |
| จอ | 2.8″ IPS, ST7789, 240×320 | SPI **80 MHz** (workshop ใช้ 40): MOSI 45, SCK 40, CS 42, DC 41, RST 39, BL 5 | แสดงผลเกม (framebuffer อยู่ใน PSRAM) |
| จอสัมผัส | CST328 (V1) / CST3530 (V2), ตรวจรุ่นอัตโนมัติ | I2C1: SDA 1, SCL 3, INT 4, RST 2 | แตะ = เริ่ม / เล่นต่อ |
| IMU | QMI8658 (accel + gyro 6 แกน) | I2C0: SDA 11, SCL 10, addr 0x6B | เอียง = บังคับยาน, เขย่า = โล่ |
| เสียง | PCM5101 I2S DAC → ลำโพง | I2S: BCK 48, WS 38, DOUT 47 | เอฟเฟกต์เสียง (chime / click / alarm) |
| ปุ่ม | BOOT (GPIO 0), PWR | GPIO | กดสั้น = เริ่ม, กดค้าง = หยุดชั่วคราว |
| RTC | PCF85063 | I2C0 addr 0x51 | (ยังไม่ใช้) |
| แบตเตอรี่ | LiPo, ตัวแบ่งแรงดัน ×3 | ADC1_CH7 (GPIO 8) | (ยังไม่ใช้) |
| USB-C | USB-Serial/JTAG ของ ESP32-S3 | — | flash firmware + serial monitor |
| ขยาย | UART | TX 43, RX 44 | (สำรองไว้สำหรับ serial-bridge) |

> **ไมโครโฟน:** ใน HAL ของ `ws28p` ฟังก์ชัน `bsp_mic_*` เป็น stub (คืน −1) จึงรับเสียงพูดบนบอร์ดนี้ไม่ได้
> ถ้าจะสั่งเกมด้วยเสียง (KWS) ต้องให้คำสั่งมาจาก PC ผ่าน USB serial หรือใช้บอร์ด `es3c28p` ที่มี codec ES8311 + mic

## อุปกรณ์ที่ต้องมี

| รายการ | จำนวน | หมายเหตุ |
|---|---:|---|
| บอร์ด WS28P | 1 | |
| สาย USB-C **แบบรับส่งข้อมูลได้** | 1 | สายชาร์จอย่างเดียวจะไม่เห็นพอร์ต |
| คอมพิวเตอร์ macOS / Windows / Linux | 1 | ติดตั้ง ESP-IDF v6.1 ([deploy.md](deploy.md)) |
| แบตเตอรี่ LiPo 3.7 V (ไม่บังคับ) | 1 | เล่นแบบไม่ต่อสาย |

## การถือบอร์ด

ถือแบบเดียวกับที่ใช้เก็บข้อมูล IMU ใน Mini-Project 2: จอหงายขึ้น สาย USB อยู่ทางขวา
เอียงขวา → ค่า `ax` เป็นบวก → ยานเลื่อนไปขวา
ถ้าทิศกลับด้าน ให้กลับเครื่องหมายใน `game_tick()` ([game.c](../firmware/main/game.c))

## ข้อจำกัดที่ต้องรู้ตอนออกแบบเกม

| เรื่อง | ค่าปัจจุบัน | ผลต่อเกม |
|---|---|---|
| ความละเอียดจอ | 320×240 (แนวนอน; ยืนยันจาก log `screen WxH` ตอนบูต) | ขนาดวัตถุ / ตัวอักษร (ฟอนต์ 8×16) |
| อัตราเฟรม | เป้า ≥ 30 FPS; วัดได้ 33.3 FPS (`FRAME_MS` = 33 ปัดเป็น 3 tick × 10 ms) | วาดเต็มจอทุกเฟรม ใช้ ~27 ms จากงบ 33 ms (ดู [software.md › ประสิทธิภาพ](software.md#ประสิทธิภาพ-fps)) |
| อัตราอ่าน IMU | 50 Hz, หน้าต่าง 100 ตัวอย่าง (2 วินาที) | ตรงกับ dataset → นำโมเดลมาใช้ได้ทันที |
| ขนาด firmware | 0x4E5B0 ไบต์ (~314 KB, build `-O2`), เหลือ 69% ของพาร์ทิชัน 1 MB | ยังมีพื้นที่สำหรับภาพ / เสียง / โมเดล |
| Flash ที่ตั้งค่าใน sdkconfig | 2 MB (ค่าเริ่มต้นของ IDF) | ถ้าใส่ asset ใหญ่ ให้เพิ่ม `CONFIG_ESPTOOLPY_FLASHSIZE` ตามขนาดจริงของบอร์ด |
