# 01 硬體接線與腳位

## 零件
- **I2C 1602 LCD**，背板 PCF8574 轉接板（已內建對比可變電阻與背光限流電阻 → 不需另買 10kΩ VR 與 220Ω）
- 4 顆按鍵（一端接腳、一端接 GND，用 Port B 內部上拉）
- **5V 無源蜂鳴器模組**（3 針：VCC / GND / I/O）

## 腳位對照（PIC18F4520 DIP-40）

| 模組 | 模組腳 | PIC 腳位 | 備註 |
| --- | --- | --- | --- |
| LCD | GND | GND | 共地 |
| LCD | VCC | +5V | |
| LCD | SCL | **Pin 18 / RC3** | MSSP I2C 時脈，`TRISC3 = 1` |
| LCD | SDA | **Pin 23 / RC4** | MSSP I2C 資料，`TRISC4 = 1` |
| LCD | **LED 兩根跳線針** | （不接 PIC） | ⚠ **必須插短路帽或用杜邦線短接**，否則背光不亮、關燈就看不到字。背板紅燈只是電源燈，不是背光 |
| 黑方拍鐘鍵 | → GND | **Pin 37 / RB4** | 按下 = Low。SETTING 中 = 下一個值（右）。原本在 RB0，讓給隊友搖桿 SW |
| 白方拍鐘鍵 | → GND | **Pin 34 / RB1** | 按下 = Low。SETTING 中 = 上一個值（左） |
| 設定/確認鍵 | → GND | **Pin 35 / RB2** | |
| 暫停/調整鍵 | → GND | **Pin 36 / RB3** | |
| 蜂鳴器 | VCC / GND | +5V / GND | |
| 蜂鳴器 | I/O | **Pin 17 / RC2 (CCP1)** | 硬體 PWM |

隊友實際接線（交接文件）：WS2812B DIN → **RC5 / pin 24**（330Ω）；搖桿 VRx/VRy → **RA0 / RA1**；搖桿 SW → **RB0 / INT0 / pin 33**。RB0 已讓給搖桿，黑方鍵改 RB4。

## LCD 背板
- 背板上 2 根 **LED 跳線腳** 串在背光電源上：**必須插短路帽**（或用母對母杜邦線短接），否則背光不亮。
- GND/VCC/SDA/SCL 用 4 條母對公杜邦線接麵包板。
- I2C 7-bit 位址：PCF8574T 多為 **0x27**，PCF8574AT 多為 **0x3F**。寫入 `SSPBUF` 要左移 1 → **0x4E** / **0x7E**（寫入）。
- PCF8574 → LCD 腳位慣例：`P0=RS, P1=RW, P2=E, P3=Backlight, P4~P7=D4~D7`（4-bit 模式）。
- 背光亮但沒字 → 先轉背板藍色可變電阻調對比。

## 必要暫存器 / config 設定
- `#pragma config PBADEN = OFF`：RB0~RB4 開機預設為類比輸入，不關的話按鍵永遠讀到 0。（或用 `ADCON1` 設數位，但 ADCON1 也影響隊友的搖桿 ADC 通道，需協調。）
- 開 Port B 內部上拉：`INTCON2bits.RBPU = 0`，`TRISB0~3 = 1`。
- MSSP I2C master：`TRISC3 = TRISC4 = 1`，由硬體控制開汲極。
- I2C 100 kHz：`SSPADD = Fosc / (4 × 100000) − 1`（Fosc 尚未定，見 open issues）。
- 蜂鳴器：CCP1 PWM 模式 + **Timer2** 決定頻率，`TRISC2 = 0`。
