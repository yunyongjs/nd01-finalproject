# Software — firmware เกมบน WS28P

## Stack

| ชั้น | ใช้อะไร | อยู่ที่ |
|---|---|---|
| Toolchain | ESP-IDF **v6.1** (CMake + Ninja, xtensa-esp-elf GCC) | `~/esp/esp-idf` |
| RTOS | FreeRTOS (มากับ ESP-IDF), ใช้ 2 core | — |
| Board HAL | ไดรเวอร์จอ / สัมผัส / IMU / เสียงของ `ws28p` | `third_party/.../ports/boards/ws28p/` |
| Runtime library | `librobotos_fw.a` — framebuffer, gfx, display, sfx (prebuilt) | `third_party/.../lib/` + `include/` |
| Sound helper | `lab_beep` (chime / click / alarm / tone) | `third_party/.../labs/common/` |
| **แอปของเรา** | เกม + input + render + task | [`firmware/main/`](../firmware/main/) |

`third_party/firmware-esp32-s3-workshop` เป็น **git submodule** ของ
[drsanti/firmware-esp32-s3-workshop](https://github.com/drsanti/firmware-esp32-s3-workshop)
ล็อกไว้ที่ commit เดียว ทุกคนที่ clone จึง build ได้ผลเหมือนกัน

## โครงสร้างโมดูล

```text
firmware/main/
├── main.c       app_main(): bsp_init() → app_start()
├── app.c/h      สร้าง task + queue, วัด FPS / เวลาเฟรม / heap แล้ว log ทุก 5 วินาที
├── input.c/h    IMU task 50 Hz, touch + BOOT → คำสั่ง, input_post() ให้ source อื่นฉีดคำสั่ง
├── gesture.c/h  หน้าต่าง IMU 100×6 + ตัวจำแนกท่าทาง  ← จุดเสียบโมเดล Edge AI
├── game.c/h     กติกาเกม (pure C ไม่มี hardware) ← ทดสอบบน PC ได้
└── render.c/h   วาด game_t ลง framebuffer แล้ว flush ครั้งเดียวต่อเฟรม
firmware/test/test_game.c   host tests ของ game + gesture
```

กติกาเกม (`game.c`) และตัวจำแนกท่าทาง (`gesture.c`) ไม่เรียกฮาร์ดแวร์เลย
จึงคอมไพล์ได้ทั้งบน ESP32-S3 และบนเครื่อง PC ด้วย `scripts/test_host.sh`
ใช้ seed และอินพุตชุดเดิม → ได้ผลเหมือนเดิมทุกครั้ง (มี test ยืนยัน)

## Tasks และการไหลของข้อมูล

```mermaid
flowchart LR
  IMU[QMI8658] -->|50 Hz| imu_task
  subgraph core0
    imu_task -->|window 100x6| gesture[gesture_classify]
  end
  imu_task -->|tilt, overwrite q| game_task
  gesture -->|CMD_SHIELD| cmdq[(cmd queue)]
  touch[Touch / BOOT] -->|CMD_CONFIRM / PAUSE| cmdq
  kws[voice / KWS - อนาคต] -.->|input_post| cmdq
  subgraph core1
    cmdq --> game_task
    game_task --> render[render_frame → LCD]
    game_task -->|sfx queue| sfx_task --> spk[PCM5101 → ลำโพง]
  end
```

| Task | Core | Priority | อัตรา | Stack | หน้าที่ |
|---|:-:|:-:|---|---:|---|
| `imu` | 0 | 5 | 50 Hz (`vTaskDelayUntil`) | 4096 | อ่าน IMU (หรือ `imu_sim` ถ้าไม่มี), เก็บหน้าต่าง, จำแนกท่าทาง 10 Hz |
| `game` | 1 | 5 | 30 Hz (`vTaskDelayUntil`) | 6144 | รับคำสั่ง, `game_tick`, วาดจอ, log สถิติ |
| `sfx` | 1 | 4 | ตามเหตุการณ์ | 4096 | เล่นเสียงจาก queue ไม่ให้เสียงไปถ่วงเฟรม |

Queue: `tilt` (ลึก 1, overwrite = ค่าล่าสุดเสมอ), `cmd` (ลึก 8), `sfx` (ลึก 4)

## อินพุต → คำสั่ง

| ที่มา | เหตุการณ์ | คำสั่ง |
|---|---|---|
| จอสัมผัส | แตะ | `CMD_CONFIRM` (เริ่ม / เล่นต่อ / เล่นใหม่) |
| BOOT | กดสั้น / กดค้าง ≥ 0.7 s | `CMD_CONFIRM` / `CMD_PAUSE` |
| IMU | เอียงซ้าย-ขวา | ค่าต่อเนื่อง `ax` → ตำแหน่งยาน |
| IMU gesture | `shake` | `CMD_SHIELD` |
| เสียง (อนาคต) | `forward` / `stop` / `left` / `right` | `CMD_CONFIRM` / `CMD_PAUSE` / `CMD_LEFT` / `CMD_RIGHT` |

คำในตารางสุดท้ายตรงกับ label ของ voice dataset ใน Mini-Project 2

## เกมตั้งต้น (Star Dodge)

เป็นเกมตัวอย่างไว้ทดสอบว่า HW + SW + การ deploy ใช้ได้ครบ เปลี่ยนเป็นเกมจริงของโครงการได้
โดยแก้แค่ `game.c` และ `render.c`

- เอียงบอร์ดเพื่อเลื่อนยาน เก็บดาว (+10) หลบอุกกาบาต (เสีย 1 ชีวิต จาก 3)
- ทุก 100 คะแนนขึ้นเลเวล ของตกเร็วขึ้นและเกิดถี่ขึ้น ได้โล่คืน 1 ครั้ง
- เขย่าบอร์ด = โล่ 3 วินาที
- ค่าที่ปรับได้รวมอยู่ต้นไฟล์ [`game.c`](../firmware/main/game.c) (`STEER_GAIN`, `FALL_SPEED_*`, `SHIELD_TICKS` …)

## จุดเสียบโมเดล Edge AI

`gesture_classify()` ใน [gesture.c](../firmware/main/gesture.c) ตอนนี้เป็น **heuristic** ที่จับได้แค่ `shake`
หน้าต่างข้อมูลถูกจัดให้ตรงกับ IMU dataset (50 Hz × 100 ตัวอย่าง, `ax ay az gx gy gz`)
เมื่อได้โมเดลที่ train จาก `nd01-mini-project-2/data/imu_dataset` แล้ว ให้แทนที่เนื้อฟังก์ชันนี้
ด้วยการเรียกโมเดล แล้วคืน label ที่มีคะแนนสูงสุด ส่วนอื่นของเกมไม่ต้องแก้

คำสั่งเสียง: task ใดก็ได้เรียก `input_post(CMD_…)` (thread-safe) เช่น task ที่อ่านคำสั่งจาก PC ผ่าน serial

## ตัวเลขที่ firmware วัดให้

ทุก 5 วินาที serial monitor จะแสดง:

```text
I (12345) game: fps=33.3 frame_avg=…us frame_max=…us draw=…us flush=…us heap=… psram=… imu=live gesture=idle
```

- `frame_avg` / `frame_max` = เวลาที่ใช้ต่อเฟรม (เฉลี่ย / แย่สุด) ไม่รวมเวลารอเฟรมถัดไป
- `draw` = ล้างจอ + วาดลง framebuffer ใน PSRAM, `flush` = ส่งภาพไปจอผ่าน SPI

ใช้ค่าพวกนี้เป็นหลักฐานในข้อเสนอโครงการได้ (FPS เฉลี่ย, เวลาเฟรมแย่สุด, หน่วยความจำคงเหลือ)
บนจอมุมขวาบนแสดง FPS และ `IMU` / `SIM` ด้วย

## ประสิทธิภาพ (FPS)

วัดบนบอร์ดจริง หน้า title, 26 ธ.ค. 2569 (log เต็มใน [`evidence/`](evidence/))

| | ก่อน | หลัง |
|---|---:|---:|
| FPS | 17.8 | **33.3** |
| เวลาเฟรมเฉลี่ย / แย่สุด | 55.8 / 61.5 ms | **27.3 / 28.2 ms** |
| `draw` | 12.8 ms | 9.8 ms |
| `flush` | 41.6 ms | 16.4 ms |
| heap ภายในคงเหลือ | 313 KB | 297 KB |

ระหว่างเล่น (35 วินาที, [`evidence/serial-2026-12-26-play.log`](evidence/serial-2026-12-26-play.log)):
FPS 33.3 ทุกช่วง 5 วินาที, เวลาเฟรมเฉลี่ย 23.1–27.8 ms, แย่สุด 28.3 ms, `draw` 5.4–10.1 ms
(หน้า title วาดตัวอักษรใหญ่จึงช้ากว่าหน้าเล่น), heap คงที่ 290 KB, ไม่มี error

สิ่งที่เปลี่ยน:

1. **ไดรเวอร์จอของเราเอง** [`main/ws28p_lcd.c`](../firmware/main/ws28p_lcd.c) (สำเนาของ `ports/boards/ws28p/st7789.c` ใน workshop ซึ่ง `main/CMakeLists.txt` ใช้แทนตัวเดิม)
   - SPI 40 → **80 MHz**: ส่งภาพเต็มจอ 153.6 KB เหลือ ~15 ms จาก ~31 ms
   - บัฟเฟอร์ DMA 2 ชุดสลับกัน (ping-pong): CPU สลับ byte ชิ้นถัดไประหว่างที่ DMA ส่งชิ้นก่อน แทนการรอทีละชิ้น
   - ตั้งหน้าต่างจอ (CASET/PASET) ครั้งเดียวต่อเฟรม แล้วส่งชิ้นถัดไปด้วย RAMWRC (0x3C) เพราะ `tx_param` ระหว่างชิ้นจะบังคับให้รอ DMA ทุกครั้ง
2. **`sdkconfig.defaults`**: CPU 160 → **240 MHz** และคอมไพล์ `-O2` แทน `-Og`

เวลาเหลือต่อเฟรมประมาณ 5 ms ถ้าเพิ่มกราฟิกจนเกินงบ ทางต่อไปคือส่งเฉพาะส่วนที่เปลี่ยน (dirty region ของ `rbgfx` รองรับอยู่แล้ว แต่ตอนนี้ `render_frame()` ล้างจอเต็มทุกเฟรม)
หรือใช้ framebuffer 2 ชุดเพื่อวาดเฟรมถัดไประหว่างที่ส่งเฟรมเดิม

**หมายเหตุ:** FreeRTOS tick = 10 ms (`CONFIG_FREERTOS_HZ=100`) ทำให้ `FRAME_MS` = 33 กลายเป็น 30 ms ต่อเฟรม เกมจึงเดินที่ 33.3 tick/s
เร็วกว่าที่ตั้งค่าความเร็วไว้สำหรับ 30 tick/s ประมาณ 11%
