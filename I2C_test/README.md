# I2C_test

I2C1으로 BMP280(기압·온도 센서)과 통신하는 프로젝트. **CubeMX + HAL**, 폴링 방식이다.
SPI에서 쓴 센서를 I2C로 읽어 두 통신을 비교한다. SPI 버전은 [SPI_test_one_BMP280](../SPI_test_one_BMP280) 참고.

**현재 상태:** 칩 ID와 기압·온도 raw 값(20비트, 보정 전)을 읽는 것을 센서로 확인했다. 아래 [결과](#결과) 참고.

I2C 프로토콜, BMP280 데이터시트, STM32 I2C 하드웨어를 공부한 내용은 **[공부_정리.md](공부_정리.md)** 에 따로 정리했다.

## 배선

통신선은 SCL, SDA 2개다. CSB와 SDO는 전압을 고정해 두는 설정용 핀이다. 전원을 뺀 상태에서 배선한다.

![BMP280 I2C 배선도](실험_사진/배선도.svg)

| 모듈 핀 | 연결할 곳 | Nucleo 위치 | 용도 |
|---|---|---|---|
| VCC | 3.3V (5V 금지) | CN6 4번 (3V3) | 전원 |
| GND | GND | CN6 6번 (GND) | 전원 |
| SCL | PA15 (I2C1_SCL) | CN7 17번 | 클록 |
| SDA | PB7 (I2C1_SDA) | CN7 21번 | 데이터 |
| CSB | 3.3V | 브레드보드에서 VCC와 연결 | I2C 모드 선택 |
| SDO | GND | 브레드보드에서 GND와 연결 | 주소 `0x76` 선택 (3.3V면 `0x77`) |

- PA15, PB7은 Arduino 헤더가 아니라 **Morpho 커넥터(CN7)** 에 있다. 17번 바로 옆 18번은 **5V**이므로 잘못 꽂지 않게 주의한다. CN7은 튀어나온 핀이라 암-수 점퍼선을 쓴다.
- **CSB**는 전원을 켤 때부터 3.3V여야 한다. 한 번이라도 Low가 되면 전원을 껐다 켤 때까지 I2C가 꺼진다.
- **SDO**를 띄워 두면 주소가 정해지지 않는다.
- **풀업 저항**이 SCL, SDA에 필요하다. MCU 내부 풀업은 꺼져 있다(`GPIO_NOPULL`). 이번에는 외부 풀업 없이도 통신이 됐으므로 배선도에는 그리지 않았다. 통신이 안 되면 대기 상태에서 두 선이 모두 약 3.3V인지 멀티미터로 확인하고, 아니면 SCL과 SDA에 3.3V로 4.7kΩ을 하나씩 단다.

## CubeMX 설정

MCU는 STM32G474RET6, 펌웨어 패키지는 STM32Cube FW_G4 V1.6.3이다.
SPI1과 CS 핀이 없고 I2C1이 추가된 것 말고는 [SPI_test](../SPI_test#cubemx-설정)와 같다.

### 1. I2C1 (Connectivity → I2C1)

| 항목 | 설정값 | 설명 |
|---|---|---|
| Mode | **I2C** | SMBus 모드는 고르지 않음 |
| 핀 | **PA15 = SCL, PB7 = SDA** | PB8(D15)은 BOOT0을 겸하는 핀이라 쓰지 않는 편이 안전 |
| I2C Speed Mode | **Standard, 약 100kHz** | |
| Timing | `0x40B285C2` | I2CCLK = PCLK1 = 170MHz 기준으로 CubeMX가 계산 |
| Addressing Mode | 7-bit | BMP280 주소가 7비트 |
| Analog Filter / Digital Filter | 켜짐 / 0 | 기본값 |
| Clock No Stretch | 꺼짐 | clock stretching 사용. 기본값 |
| Own Address, Dual Address, General Call | 0, 꺼짐, 꺼짐 | STM32가 슬레이브일 때만 쓰는 항목. 기본값 |
| 인터럽트, DMA | 사용 안 함 | 6바이트만 읽으므로 폴링으로 충분 |

GPIO는 CubeMX가 두 핀 모두 `GPIO_MODE_AF_OD`(오픈드레인), `GPIO_NOPULL`(내부 풀업 없음), `GPIO_AF4_I2C1`로 만든다.

### 2. 나머지

| 항목 | 설정값 |
|---|---|
| SYS → Debug | Serial Wire (PA13, PA14) |
| 클록 | HSI 16MHz → PLL (/4, x85, /2) → **170MHz** |
| LPUART1 | PA2(TX), PA3(RX), 115200bps. 이 코드에서는 쓰지 않음 |

## BMP280 설정

| 레지스터 | 값 | 뜻 |
|---|---|---|
| `0xF4` ctrl_meas | **`0x2B`** = `001 010 11` | 온도 x1, 기압 x2 오버샘플링, Normal 모드 |
| `0xF5` config | `0x00` (쓰지 않음, 기본값) | 측정 사이 대기 0.5ms, IIR 필터 꺼짐 |

측정 한 번에 보통 7.5ms, 초당 약 125번 측정한다. 코드는 0.5초마다 읽는다. 비트별 뜻과 다른 설정값은 [공부_정리.md](공부_정리.md#2-bmp280-데이터시트)에 있다.

## 코드 (`Core/Src/main.c`)

HAL에는 7비트 주소를 **왼쪽으로 한 칸 밀어서** 넣는다. R/W 비트, ACK/NACK, 반복 START, STOP은 HAL과 하드웨어가 처리한다.

```c
#define BMP280_ADDR (0x76 << 1)

// 시작할 때 한 번
ret = HAL_I2C_Mem_Read(&hi2c1, BMP280_ADDR, 0xD0, I2C_MEMADD_SIZE_8BIT, &id, 1, 100);     // 칩 ID 읽기
ret = HAL_I2C_Mem_Write(&hi2c1, BMP280_ADDR, 0xF4, I2C_MEMADD_SIZE_8BIT, &ctrl, 1, 100);  // 측정 시작 (0x2B)

// 0.5초마다: buf[0~2] = 기압, buf[3~5] = 온도
ret = HAL_I2C_Mem_Read(&hi2c1, BMP280_ADDR, 0xF7, I2C_MEMADD_SIZE_8BIT, buf, 6, 100);
```

SPI와 달리 레지스터 번호에 `& 0x7F`를 하지 않고 그대로 쓴다. 20비트로 합치는 코드는 SPI 때와 같다.

1. 칩 ID를 읽어 통신이 되는지 확인한다.
2. `0xF4`에 `0x2B`를 써서 측정을 시작한다. 센서가 기억하므로 한 번만 쓴다.
3. 0.5초마다 `0xF7`부터 6바이트를 한 번에 읽어 `press`, `temp`로 합친다.

## 확인 방법과 결과

디버그로 실행하고 Live Expressions에 `id`, `ret`, `press`, `temp`를 추가한다. 손가락을 대서 `temp`가 올라가면 정상이다.

| 결과 | 뜻 |
|---|---|
| `HAL_OK`, `id = 0x58` (10진수 88) | 성공 |
| `HAL_OK`, `id = 0x60` | 통신은 성공, 칩이 BME280 |
| `HAL_ERROR` | 응답 없음(NACK). `<< 1`, CSB, SDO(주소), 배선 확인 |
| `HAL_BUSY`, `HAL_TIMEOUT` | SCL이나 SDA가 Low에 묶였을 수 있음. 풀업, 배선 확인 |

### 결과

| 항목 | 읽은 값 | 판단 |
|---|---|---|
| `id` | 88 (`0x58`) | BMP280이 맞음. 주소와 배선 정상 |
| `press` | 343072 | SPI로 읽은 값(341704)과 비슷한 범위 |
| `temp` | 527520 | SPI로 읽은 값(517296)과 비슷한 범위. 손가락을 대면 바로 올라감 |

`buf`로 직접 계산해도 맞는다. `temp` = (128 << 12) | (202 << 4) | (0 >> 4) = 527520

![Live Expressions에서 읽은 id, buf, press, temp](실험_사진/20270102_Live_Expressions_id_88.png)

## 실험 사진

| 전체 | 브레드보드 배선 |
|---|---|
| ![보드와 브레드보드 전체](실험_사진/20270102_전체_배선.jpg) | ![브레드보드에 꽂은 BMP280](실험_사진/20270102_BMP280_브레드보드_배선.jpg) |

![Nucleo 쪽 배선](실험_사진/20270102_NUCLEO_배선.jpg)

사진에서는 선이 브레드보드의 다른 줄을 거쳐 가므로 배선도와 선의 모양과 색이 다르다. 옆에 놓인 모듈은 연결하지 않은 것이다.

## 남은 작업

- [ ] 오실로스코프로 START와 ACK 확인 ([보는 법](공부_정리.md#5-오실로스코프로-보는-법))
- [ ] 보정 공식으로 ℃, hPa 구하기 (드론에서 고도가 필요할 때)

## 참고

- BMP280 데이터시트 BST-BMP280-DS001-11 (Rev 1.14)
- RM0440 Rev 9, 39장: I2C
- UM2505 Rev 7: Nucleo 커넥터 핀 배치
