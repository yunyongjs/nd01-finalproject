# Deploy ลงบอร์ด WS28P

## 1. ติดตั้งครั้งแรก

| ต้องมี | ตรวจด้วย |
|---|---|
| ESP-IDF v6.1 ที่ `~/esp/esp-idf` (หรือตั้ง `IDF_PATH`) | `ls ~/esp/esp-idf/export.sh` |
| git | `git --version` |
| สาย USB-C แบบรับส่งข้อมูลได้ | เสียบแล้วเห็น `/dev/cu.usbmodem*` |

ถ้ายังไม่มี ESP-IDF ให้ทำตาม
[CLASSROOM-SETUP.md](../third_party/firmware-esp32-s3-workshop/CLASSROOM-SETUP.md) ของ workshop

```bash
git clone --recurse-submodules https://github.com/yunyongjs/nd01-finalproject.git
cd nd01-finalproject
# ถ้า clone มาโดยไม่มี --recurse-submodules:
git submodule update --init --recursive
```

## 2. Build → Flash → Monitor (macOS / Linux)

```bash
scripts/deploy.sh ports      # ดูพอร์ต — ควรเห็น /dev/cu.usbmodemXXXX
scripts/deploy.sh build      # คอมไพล์อย่างเดียว (ไม่ต้องต่อบอร์ด)
scripts/deploy.sh flash      # build + flash
scripts/deploy.sh all        # build + flash + monitor  (ออกจาก monitor: Ctrl+])
scripts/deploy.sh monitor    # ดู log อย่างเดียว
scripts/deploy.sh clean      # fullclean (ใช้เมื่อเปลี่ยนบอร์ดหรือ build เพี้ยน)

# ระบุพอร์ต / บอร์ดเอง
scripts/deploy.sh all -p /dev/cu.usbmodem1101 -b ws28p
```

สคริปต์จะ source `export.sh` ของ ESP-IDF ให้เอง, ตั้ง target เป็น `esp32s3` ครั้งแรก,
และดึง submodule ให้ถ้ายังไม่มี

**ใน VS Code:** `Cmd+Shift+B` = Build หรือ `Terminal → Run Task…` → `WS28P: Build + Flash + Monitor`

## 3. Windows (ESP-IDF PowerShell)

```powershell
cd nd01-finalproject\firmware
idf.py -DBOARD=ws28p set-target esp32s3      # ครั้งแรกครั้งเดียว
idf.py -DBOARD=ws28p build flash monitor -p COM5
```

## 4. ตรวจว่า deploy สำเร็จ

1. จอแสดง **STAR DODGE** และข้อความ `TAP / BOOT to start` กะพริบ
2. มุมขวาบนขึ้น `IMU` สีเขียว (ถ้าเป็น `SIM` สีเหลือง = อ่าน IMU ไม่ได้ ใช้ข้อมูลจำลองแทน)
3. แตะจอ → มีเสียง chime และเกมเริ่ม, เอียงบอร์ดแล้วยานเลื่อนตาม
4. Serial monitor ขึ้น `game: screen 320x240` และ `game: fps=…` ทุก 5 วินาที

## 5. แก้ปัญหา

| อาการ | วิธีแก้ |
|---|---|
| `no board serial port found` | ใช้สาย USB-C ที่รับส่งข้อมูลได้, ลองพอร์ตอื่น, ปิดโปรแกรมที่เปิดพอร์ตค้างอยู่ (เช่น แท็บ browser ของ workshop, monitor อื่น) |
| flash ไม่เข้า / `Failed to connect` | ถอดสาย → กด **BOOT** ค้างไว้ขณะเสียบสายกลับ → ปล่อย BOOT แล้ว flash ใหม่ (เข้า download mode) |
| `Python virtual environment … not found` | มี venv ของโปรเจกต์อื่น active อยู่ — `deactivate` ก่อน (สคริปต์จัดการให้แล้ว ถ้าเรียก `idf.py` เองต้องทำเอง) |
| `No module named 'rich_click'` | ซ่อม venv ของ IDF: `cd ~/esp/esp-idf && ./install.sh esp32s3` |
| `workshop repo not found` | `git submodule update --init --recursive` |
| `undefined reference` หลังเพิ่มไฟล์ `.c` | `scripts/deploy.sh clean` แล้ว build ใหม่ (CMake GLOB ไม่รีเฟรชเอง) |
| จอขึ้น `SIM` | IMU ไม่ตอบ — ถอดสายเสียบใหม่ / ตรวจว่าเลือกบอร์ด `ws28p` |
| ยานเลื่อนกลับทิศ | ถือบอร์ดให้สาย USB อยู่ทางขวา หรือกลับเครื่องหมาย `tilt_x` ใน `game.c` |

## ตรวจเครื่องด้วย `rb doctor` ของ workshop

```bash
W=third_party/firmware-esp32-s3-workshop
$W/rbdev/mac/rbdev doctor --workshop $W     # ตรวจ ESP-IDF, Python, พอร์ต (Linux: rbdev/linux/rbdev)
```
