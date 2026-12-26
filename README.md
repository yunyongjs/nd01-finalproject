# ND01 Final Project — เกมบนบอร์ด ESP32-S3 WS28P

| | |
|---|---|
| **ชื่อ** | ยรรยง จันทร์สวย |
| **รหัส / Module** | ND69-1 (ND01 — Embedded & Hardware) |
| **โจทย์** | [kmutt-nd69 › Week 12 Final Project](https://github.com/drsanti/kmutt-nd69/blob/main/nd1/docs/week12/README.md) — ข้อเสนอโครงการเพื่อขอทุน |
| **บอร์ด** | Waveshare ESP32-S3-Touch-LCD-2.8 (`ws28p`) |
| **กำหนดส่ง** | 10 มกราคม 2570 |

Repo นี้เก็บส่วน **Hardware / Software ของเกม** และ **ขั้นตอน deploy ลง WS28P**
ซึ่งเป็นหลักฐานทางเทคนิคประกอบข้อเสนอโครงการ (ตัวเอกสารข้อเสนอและ presentation แยกทำต่างหาก)

## สถานะ

- [x] Firmware เกมตั้งต้น build ผ่านด้วย ESP-IDF v6.1 (`nd01_game.bin` ~314 KB, พาร์ทิชันเหลือ 69%)
- [x] Host tests ของกติกาเกม + ตัวจำแนกท่าทาง ผ่าน
- [x] สคริปต์ deploy + VS Code tasks
- [x] Flash ลงบอร์ดจริงและบันทึก FPS / heap จาก serial log ([docs/evidence/](docs/evidence/))
- [x] ปรับให้ได้ ≥ 30 FPS: 17.8 → **33.3 FPS** (เฟรมละ ~27 ms) — ดู [docs/software.md › ประสิทธิภาพ](docs/software.md#ประสิทธิภาพ-fps)
- [x] ทดสอบ FPS ตอนเล่นจริง: 33.3 FPS ตลอด, เฟรมแย่สุด 28.3 ms
- [ ] แทน heuristic ใน `gesture_classify()` ด้วยโมเดลจาก Mini-Project 2
- [ ] ออกแบบเกมจริงของโครงการ (แก้ `game.c` / `render.c`)
- [ ] เอกสารข้อเสนอโครงการ

## เริ่มต้นเร็ว

```bash
git clone --recurse-submodules https://github.com/yunyongjs/nd01-finalproject.git
cd nd01-finalproject
scripts/test_host.sh          # ทดสอบกติกาเกมบน PC (ไม่ต้องมีบอร์ด)
scripts/deploy.sh all         # build + flash + monitor ลง WS28P
```

รายละเอียดและวิธีแก้ปัญหา: [docs/deploy.md](docs/deploy.md)

## เอกสาร

| ไฟล์ | เนื้อหา |
|---|---|
| [docs/hardware.md](docs/hardware.md) | อุปกรณ์บนบอร์ด, ขา GPIO, อุปกรณ์ที่ต้องมี, ข้อจำกัด |
| [docs/software.md](docs/software.md) | Stack, โมดูล, FreeRTOS tasks, อินพุต → คำสั่ง, จุดเสียบโมเดล Edge AI |
| [docs/deploy.md](docs/deploy.md) | ติดตั้ง, build / flash / monitor (macOS, Linux, Windows), แก้ปัญหา |

## โครงสร้าง

```text
nd01-finalproject/
├── firmware/                  ESP-IDF project (target esp32s3, BOARD=ws28p)
│   ├── main/                  main · app · input · gesture · game · render
│   ├── test/test_game.c       host tests
│   └── sdkconfig.defaults     เปิด Octal PSRAM (framebuffer จอ)
├── scripts/
│   ├── deploy.sh              build | flash | all | monitor | clean | ports
│   └── test_host.sh           คอมไพล์ + รัน host tests
├── third_party/
│   └── firmware-esp32-s3-workshop/   git submodule: librobotos_fw.a + board HAL
├── docs/
└── .vscode/                   tasks: Build / Flash / Monitor / Host tests
```

## ต่อยอดจากงานก่อนหน้า

- [nd01-mini-project-2](https://github.com/yunyongjs/nd01-mini-project-2): IMU dataset (50 Hz × 2 s, 5 ท่า) และ voice dataset (5 คำสั่ง)
  ซึ่ง firmware นี้รับรูปแบบข้อมูลเดียวกันไว้แล้ว (ดู [จุดเสียบโมเดล](docs/software.md#จุดเสียบโมเดล-edge-ai))
- [firmware-esp32-s3-workshop](https://github.com/drsanti/firmware-esp32-s3-workshop): runtime library และ board HAL ของ workshop
