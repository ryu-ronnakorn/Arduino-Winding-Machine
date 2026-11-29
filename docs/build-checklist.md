# Checklist — สร้างเครื่อง FY-180 Humbucker Winder ตั้งแต่ต้นจนจบ

> **กฎเหล็ก:** ห้ามข้าม Phase — ทุก phase ต้องผ่านก่อนไป phase ถัดไป

---

## Phase 0 — เตรียมการก่อนเริ่ม

### 0.1 รวบรวมอุปกรณ์

- [ ] เช็คว่ามีของในมือครบตามรายการ (ของเก่า + ของซื้อเพิ่ม)
- [ ] ซื้อ Arduino Nano/Uno (ถ้ายังไม่มี)
- [ ] ซื้อ LTV4N35 × 5 ตัว
- [ ] ซื้อ EL MOC3021 × 5 ตัว
- [ ] ซื้อ BTA16-600B × 2 ตัว + heatsink TO-220
- [ ] ซื้อ Diametrically magnetized magnet 6×2.5mm × 3 ตัว
- [ ] ซื้อ Fuse holder + fuse 3A
- [ ] ซื้อ Toggle switch 250VAC (E-Stop)
- [ ] ซื้อ X2 capacitor 0.1µF/275VAC
- [ ] ซื้อ Capacitor 0.01µF/400V (snubber)
- [ ] ซื้อ Capacitor 100µF/25V (สำหรับ A4988 VMOT)
- [ ] เตรียม wire guide (ceramic หรือ tube พลาสติก)
- [ ] เตรียมตัวต้านทาน: 33kΩ 1W × 2, 10kΩ, 330Ω, 360Ω, 100Ω, 4.7kΩ × 2

### 0.2 เตรียมเครื่องมือ

- [ ] หัวแร้ง + ตะกั่ว + flux
- [ ] มัลติมิเตอร์
- [ ] สาย jumper (male-male, male-female)
- [ ] Breadboard ขนาดกลาง-ใหญ่
- [ ] ไขควง (M3, M4, M5)
- [ ] หลอดไฟ AC 60W + ขั้วหลอด (สำหรับทดสอบ TRIAC)
- [ ] Heat shrink tube
- [ ] คีมตัด คีมปอกสาย

### 0.3 เตรียมซอฟต์แวร์

- [ ] ติดตั้ง Arduino IDE
- [ ] ติดตั้ง libraries: LiquidCrystal_I2C, Keypad, Keypad_I2C, AS5600 (Rob Tillaart), AccelStepper
- [ ] ดาวน์โหลด i2c_scanner sketch (จาก Arduino examples)

---

## Phase 1 — Power System (ทำก่อนเสมอ)

### 1.1 ทดสอบ PSU 12V

- [ ] เสียบ PSU 12V 5A เข้าไฟ AC วัด output
- [ ] ตรวจสอบว่าได้ 12.0V ± 0.3V
- [ ] ดูว่าไม่ร้อนผิดปกติเมื่อเปิดทิ้งไว้ 5 นาที

### 1.2 ปรับ LM2596 ให้ออก 5V

- [ ] ต่อ input ของ LM2596 เข้า 12V จาก PSU
- [ ] วัด output ของ LM2596 ด้วยมัลติมิเตอร์
- [ ] หมุน trim pot บน LM2596 จนได้ 5.00V พอดี (อย่าให้เกิน 5.2V)
- [ ] ทดสอบโหลด: ต่อ R 100Ω เข้า output ดูว่าแรงดันยังคงที่

### 1.3 ทดสอบ Arduino

- [ ] ต่อ Arduino เข้า USB ดูว่าไฟ ON ติด
- [ ] อัปโหลด Blink sketch ดูว่า LED on-board กระพริบ
- [ ] ทดสอบจ่ายไฟ 5V จาก LM2596 (ตัด USB) — ต่อเข้า 5V pin → ดูว่า Arduino ทำงาน

---

## Phase 2 — I2C Bus + LCD + Keypad

### 2.1 ต่อสาย I2C bus

- [ ] ต่อ Arduino A4 (SDA) ไปยัง LCD backpack SDA
- [ ] ต่อ Arduino A5 (SCL) ไปยัง LCD backpack SCL
- [ ] ต่อ Arduino +5V → LCD VCC
- [ ] ต่อ Arduino GND → LCD GND

### 2.2 ทดสอบ LCD

- [ ] อัปโหลด i2c_scanner sketch
- [ ] เปิด Serial Monitor — ดูว่าเจอ address 0x27 (หรือ 0x3F แล้วแต่ backpack)
- [ ] อัปโหลด HelloWorld ของ LiquidCrystal_I2C
- [ ] ปรับ contrast pot บน backpack จนเห็นตัวอักษร
- [ ] **เป้าหมาย:** เห็นข้อความบนจอ LCD ครบ 16×2

### 2.3 ตั้ง address ของ PCF8574 GPIO

- [ ] ตรวจสอบ jumper A0, A1, A2 บน PCF8574 GPIO module → ทั้ง 3 ต่อ GND
- [ ] ต่อ PCF8574 GPIO เข้า I2C bus เดียวกันกับ LCD
- [ ] รัน i2c_scanner อีกครั้ง — ต้องเจอ ทั้ง 0x20 (PCF8574) และ 0x27 (LCD)

### 2.4 ต่อ Keypad 4×4 เข้า PCF8574

- [ ] บัดกรีหรือต่อสาย: PCF8574 P0–P3 → Keypad ROW 1–4
- [ ] PCF8574 P4–P7 → Keypad COL 1–4
- [ ] อัปโหลด Keypad_I2C example
- [ ] ทดสอบกดปุ่ม → Serial Monitor แสดงตัวอักษรถูกต้องครบทุกปุ่ม
- [ ] **เป้าหมาย:** กดปุ่ม 1-9, *, #, A-D ได้ครบ

---

## Phase 3 — Rotary Encoder

### 3.1 ต่อ KY-040

- [ ] ต่อ Arduino D9 → KY-040 CLK
- [ ] ต่อ Arduino D10 → KY-040 DT
- [ ] ต่อ Arduino D11 → KY-040 SW
- [ ] ต่อ Arduino +5V → KY-040 +
- [ ] ต่อ Arduino GND → KY-040 GND

### 3.2 ทดสอบ encoder

- [ ] อัปโหลด encoder test sketch (อ่าน CLK + DT + แสดงทิศทาง)
- [ ] หมุน CW → ค่าเพิ่ม
- [ ] หมุน CCW → ค่าลด
- [ ] กดปุ่ม → SW = 0 (LOW)
- [ ] **เป้าหมาย:** อ่านทิศทางและกดปุ่มได้ถูกต้อง

---

## Phase 4 — Turn Counter (AS5600)

### 4.1 ติดตั้งฮาร์ดแวร์

- [ ] ตัดให้ปลาย spindle เรียบ ทำ flat surface
- [ ] ติด magnet diametric ที่ปลาย spindle ด้วย epoxy (รอ 24 ชม. ให้แห้ง)
- [ ] ทำ bracket ยึด AS5600 ห่างจากแม่เหล็ก 1-2mm
- [ ] จัดให้ chip อยู่ตรงกลางแม่เหล็กพอดี

### 4.2 ต่อสาย AS5600

- [ ] ต่อ AS5600 SDA → Arduino A4 (ใช้ bus เดียวกับ LCD)
- [ ] ต่อ AS5600 SCL → Arduino A5
- [ ] ต่อ AS5600 VCC → +5V (เช็ค spec บอร์ดก่อนว่ารับ 5V ได้)
- [ ] ต่อ AS5600 GND → GND

### 4.3 ทดสอบการอ่านมุม

- [ ] รัน i2c_scanner — ต้องเจอ 0x20, 0x27, 0x36 ครบ 3 address
- [ ] อัปโหลด AS5600 example sketch
- [ ] หมุน spindle ด้วยมือ — Serial Monitor แสดงค่ามุม 0–4095 เปลี่ยนตาม
- [ ] Magnet Status: ตรวจ register STATUS (0x0B) ต้องไม่ขึ้น "MH" หรือ "ML"

### 4.4 ทดสอบนับรอบ

- [ ] เขียน sketch นับรอบจากการข้าม 4095→0
- [ ] หมุน spindle 10 รอบด้วยมือ → ตัวนับต้องแสดง 10
- [ ] ทดสอบหมุนกลับ → ตัวนับต้องลดลง

---

## Phase 5 — Traverse System

### 5.1 ประกอบ mechanical

- [ ] ยึด NEMA17 เข้ากับ L-bracket
- [ ] ต่อ coupling ระหว่าง motor shaft กับ T8 lead screw
- [ ] ติดตั้ง bearing block (KP08) ที่ปลายอีกฝั่งของ lead screw
- [ ] ยึด MGN12 rail บน mounting plate ขนานกับ lead screw
- [ ] ใส่ T8 nut กับ MGN12 carriage ด้วย adapter
- [ ] ทดสอบหมุน lead screw ด้วยมือ → carriage เลื่อนลื่น ไม่ติด
- [ ] ติดตั้ง endstop ทั้งสองข้างของ rail

### 5.2 ตั้งค่า A4988

- [ ] ตั้ง Vref = 0.4V (วัดที่ pot ทอง บน A4988 ขณะมีไฟเข้า VMOT)
- [ ] ตั้ง MS1, MS2, MS3 → +5V (1/16 microstepping)
- [ ] เชื่อม RST ↔ SLP ด้วย jumper

### 5.3 ต่อสาย A4988

- [ ] ต่อ Arduino D5 → A4988 STEP
- [ ] ต่อ Arduino D6 → A4988 DIR
- [ ] ต่อ Arduino +5V → A4988 VDD
- [ ] ต่อ Arduino GND → A4988 GND (logic)
- [ ] ต่อ A4988 EN → GND
- [ ] ต่อ PSU 12V (+) → A4988 VMOT (พร้อม cap 100µF คร่อม VMOT↔GND ใกล้ๆ)
- [ ] ต่อ PSU 12V (−) → A4988 GND (motor)
- [ ] ต่อขดลวด NEMA17 (ใช้มัลติมิเตอร์เช็คคู่ขดก่อน)

### 5.4 ต่อ Endstop

- [ ] Endstop L COM → Arduino D7
- [ ] Endstop L NO → GND
- [ ] Endstop R COM → Arduino D8
- [ ] Endstop R NO → GND

### 5.5 ทดสอบ Stepper

- [ ] อัปโหลด AccelStepper basic example
- [ ] Stepper หมุนได้นุ่มนวลไม่กระตุก
- [ ] ทดสอบ homing: stepper เลื่อนไปทาง L จน endstop trigger → หยุด
- [ ] ทดสอบกลับทิศ: stepper กลับไปฝั่ง R จน trigger → หยุด
- [ ] ทดสอบเคลื่อนที่ระยะแน่นอน: สั่งเลื่อน 10mm → วัดด้วยไม้บรรทัดต้องได้ 10mm

---

## Phase 6 — AC Dimmer (TRIAC) — ⚡ ทดสอบกับหลอดไฟก่อน!

### 6.1 ประกอบวงจร zero-cross detector บน breadboard

- [ ] ต่อ R 33kΩ × 2 (1W) อนุกรมกับ LTV4N35 LED ฝั่ง AC
- [ ] ต่อ LTV4N35 collector → Arduino D2
- [ ] ต่อ R 10kΩ pull-up จาก D2 ไป +5V
- [ ] ต่อ LTV4N35 emitter → GND

### 6.2 ประกอบวงจร TRIAC fire

- [ ] ต่อ Arduino D3 → R 330Ω → MOC3021 anode (pin 1)
- [ ] ต่อ MOC3021 cathode (pin 2) → GND
- [ ] ต่อ MOC3021 pin 6 → AC Live (after fuse + switch)
- [ ] ต่อ MOC3021 pin 4 → R 360Ω → BTA16 Gate
- [ ] ต่อ BTA16 T1 → AC Live
- [ ] ต่อ BTA16 T2 → หลอดไฟ 60W
- [ ] ต่อหลอดไฟอีกขั้ว → AC Neutral
- [ ] ใส่ Snubber (R 100Ω + C 0.01µF/400V) คร่อม BTA16 T1↔T2

### 6.3 ใส่ความปลอดภัย

- [ ] ใส่ Fuse 3A ในสาย AC Live
- [ ] ใส่ Toggle switch ต่ออนุกรมหลัง fuse
- [ ] ตรวจสอบทุกจุดต่อด้วยมัลติมิเตอร์ (continuity test)
- [ ] ห้ามจับวงจร AC ขณะเปิดไฟ

### 6.4 ทดสอบ zero-cross

- [ ] อัปโหลด sketch ที่นับ zero-cross interrupt + แสดงทุก 1 วินาที
- [ ] เปิดไฟ → ต้องเห็นค่าประมาณ 100/วินาที (50Hz × 2)

### 6.5 ทดสอบ dimming กับหลอดไฟ

- [ ] อัปโหลด sketch ทดสอบ dimming (phase delay 1000–9000µs)
- [ ] เปิดไฟ → หลอดสว่างเต็มที่ที่ delay = 1000µs
- [ ] เพิ่ม delay → หลอดหรี่ลง
- [ ] delay = 9000µs → หลอดดับเกือบสนิท
- [ ] **เป้าหมาย:** dim หลอดได้นุ่มนวล ไม่กระพริบไม่สั่น

---

## Phase 7 — Safety Relay

### 7.1 ต่อ Relay module

- [ ] ต่อ Arduino +5V → Relay VCC
- [ ] ต่อ Arduino GND → Relay GND
- [ ] ต่อ Arduino D4 → Relay IN
- [ ] ต่อ BTA16 T2 → Relay COM (เลิกต่อตรงไปหลอด)
- [ ] ต่อ Relay NO → หลอดไฟ
- [ ] ใส่ X2 cap 0.1µF/275VAC คร่อม COM↔NO

### 7.2 ทดสอบ Relay

- [ ] D4 = HIGH → relay click → หลอดติด (ทำงาน TRIAC dimming ตามปกติ)
- [ ] D4 = LOW → relay click → หลอดดับทันที
- [ ] ทดสอบ soft-stop: ramp delay 1000→9000µs ใน 500ms แล้ว D4 LOW

---

## Phase 8 — เชื่อมต่อมอเตอร์จริง (เปลี่ยนจากหลอดไฟ)

### 8.1 ทำความสะอาดเครื่อง FY-180

- [ ] ถอด foot pedal เดิมออก
- [ ] ตามสายจาก foot pedal กลับไปที่ตัวเครื่อง บันทึกว่าเส้นไหนเป็น Live, Neutral, Motor
- [ ] ทำความสะอาดจุดต่อ

### 8.2 ต่อมอเตอร์เข้าวงจร

- [ ] ปิดไฟ AC ทั้งหมดก่อน
- [ ] เปลี่ยนจากหลอดไฟ → มอเตอร์ HC-180W
- [ ] เช็คทุกจุดต่อด้วยมัลติมิเตอร์อีกครั้ง
- [ ] ครั้งแรกเปิดไฟ ให้อยู่ห่างเครื่อง พร้อมตัดไฟทันทีถ้าผิดปกติ

### 8.3 ทดสอบมอเตอร์ที่ low speed

- [ ] เปิดไฟ → relay ON → ตั้ง phase delay 7000µs (ช้ามาก)
- [ ] มอเตอร์ต้องหมุนช้าๆ ไม่กระตุก
- [ ] ค่อยๆ ลด delay → มอเตอร์เร็วขึ้น
- [ ] **เป้าหมาย:** ปรับ speed 0-100% ได้นุ่มนวล ไม่มี spark ที่ brush เกินปกติ

---

## Phase 9 — Integration

### 9.1 ติดตั้ง AS5600 บน FY-180

- [ ] ทำ bracket ยึด AS5600 บนโครงเครื่องใกล้ปลาย spindle
- [ ] ติดตั้งให้ chip อยู่ตรงกลางแม่เหล็ก
- [ ] ทดสอบหมุน spindle ด้วยมือ → AS5600 อ่านค่าได้

### 9.2 ติดตั้ง Traverse บน FY-180

- [ ] ติดตั้ง mounting plate / linear stage บนโครงเครื่อง
- [ ] จัดให้ wire guide อยู่ระดับเดียวกับ bobbin
- [ ] ทดสอบ homing ครบเส้น → carriage วิ่งไปกลับได้สมบูรณ์

### 9.3 ติดตั้งกล่อง control

- [ ] ใส่ Arduino + breadboard/PCB เข้ากล่อง IP65
- [ ] ติด LCD + keypad + KY-040 + emergency stop หน้ากล่อง
- [ ] เดินสายให้เรียบร้อย แยก AC กับ DC ห่างกัน
- [ ] ใช้ heat shrink tube หุ้มจุดต่อ AC ทุกจุด

---

## Phase 10 — Firmware Integration

### 10.1 รวมโค้ดทุกโมดูล

- [ ] ใช้ brief v2 → ได้โค้ดครบทุกไฟล์
- [ ] อัปโหลดโค้ดเต็มเข้า Arduino
- [ ] เปิดเครื่อง → LCD แสดง greeting → homing → main screen

### 10.2 ทดสอบ UI

- [ ] กด A → ตั้ง target turns = 100 (ทดสอบจำนวนน้อยก่อน)
- [ ] กด B → ตั้ง traverse width = 20mm
- [ ] หมุน KY-040 → speed % เปลี่ยน
- [ ] กดค้าง KY-040 2 วินาที → motor START

### 10.3 ทดสอบ end-to-end

- [ ] ไม่ใส่ลวดก่อน — หมุน bobbin เปล่าๆ ดูว่า traverse ทำงานพร้อม spindle
- [ ] ครบ 100 รอบ → soft-stop → motor หยุด → DONE
- [ ] ทดสอบกับลวดเส้นใหญ่ (AWG 30 หรือลวดทดลอง) ก่อน
- [ ] สุดท้ายทดสอบกับ AWG 42 และ Humbucker bobbin จริง

---

## Phase 11 — Calibration & Tuning

### 11.1 ปรับ traverse sync

- [ ] วัดขนาดลวดจริงด้วยไมโครมิเตอร์
- [ ] อัปเดตค่า `WIRE_DIAM_MM` ใน config.h
- [ ] ทดสอบพันแล้วดูว่าลวดเรียงสม่ำเสมอ ไม่ซ้อน ไม่ห่าง

### 11.2 ปรับ wire tension

- [ ] เพิ่ม felt tensioner หรือ magnetic tensioner ก่อน wire guide
- [ ] ทดสอบความตึงให้ลวดไม่หย่อน ไม่ขาด

### 11.3 บันทึก profile

- [ ] บันทึกค่า target turns + speed + tension ที่ใช้ได้ดี
- [ ] วัดค่า DC resistance + inductance ของ pickup ที่พันเสร็จเทียบกับ standard

---

## Phase 12 — Final Quality Check

- [ ] เครื่องเปิด-ปิดได้ปลอดภัย ไม่มีไฟรั่ว (วัดด้วยมัลติมิเตอร์ระหว่างกล่อง ↔ GND)
- [ ] Emergency stop ตัดได้ทุกสภาวะ
- [ ] Counter แม่นยำ ±1 รอบ ที่ 1000 รอบ
- [ ] Traverse ไม่หลุด step หลังพัน 8000 รอบ
- [ ] ไม่มี EMI รบกวน Arduino reset ระหว่างใช้งาน
- [ ] ทดสอบพันต่อเนื่อง 3 bobbin ติดกันได้ไม่มีปัญหา

---

## บันทึกค่าที่วัดได้

| วันที่ | รายการ | ค่าที่วัดได้ | หมายเหตุ |
|--------|--------|-------------|---------|
|        | PSU 12V output |  |  |
|        | LM2596 5V output |  |  |
|        | A4988 Vref |  |  |
|        | Zero-cross count/sec |  |  |
|        | Wire diameter (µm) |  |  |
|        | Bobbin 1 — DC resistance |  |  |
|        | Bobbin 1 — Inductance |  |  |

---

## Tips ระหว่างทำ

- **ห้ามข้าม Phase** — ทุก phase ต้องผ่านก่อนไป phase ถัดไป
- **เก็บภาพ + วิดีโอ** ระหว่างทำเป็น reference ตอนแก้ปัญหา
- **บันทึกค่าที่วัดได้** ทุกครั้ง (Vref, voltage, RPM, etc.)
- **อย่าทำงาน AC ตอนเหนื่อย** ความผิดพลาดเล็กน้อยอาจเป็นอันตราย
- **มีคนอื่นอยู่ด้วยตอนทดสอบ AC ครั้งแรก** เผื่อเกิดเหตุ
