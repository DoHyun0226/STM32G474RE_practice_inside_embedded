# I2C_test

I2C1으로 BMP280(기압·온도 센서)과 통신하는 프로젝트. **CubeMX + HAL**, 폴링 방식이다.
SPI에서 쓴 센서를 I2C로 읽어 두 통신을 비교한다. SPI 버전은 [SPI_test_one_BMP280](../SPI_test_one_BMP280) 참고.

**현재 상태:** 칩 ID와 기압·온도 raw 값(20비트, 보정 전)을 읽는 예제 코드를 넣고 빌드까지 확인했다. 센서를 연결해서 확인한 결과는 아직 없다.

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
- **풀업 저항**이 SCL, SDA에 필요하다. MCU 내부 풀업은 꺼져 있다(`GPIO_NOPULL`). 이 모듈에는 보통 풀업이 들어 있어 배선도에는 그리지 않았다. 통신하지 않을 때 두 선이 모두 약 3.3V인지 멀티미터로 확인하고, 아니면 SCL과 SDA에 3.3V로 4.7kΩ을 하나씩 단다.

## CubeMX 설정

MCU는 STM32G474RET6, 펌웨어 패키지는 STM32Cube FW_G4 V1.6.3이다.
SYS, RCC, LPUART1, 클록(HSI → PLL → 170MHz), Project Manager 설정은 [SPI_test](../SPI_test#cubemx-설정)와 같다. SPI1과 CS 핀은 없고 I2C1이 추가됐다.

**Connectivity → I2C1**

| 항목 | 설정값 | 설명 |
|---|---|---|
| Mode | **I2C** | PA15(SCL), PB7(SDA), 오픈드레인. SMBus 모드는 고르지 않음 |
| 속도 | 약 100kHz (Standard) | |
| Timing | `0x40B285C2` | I2CCLK = PCLK1 = 170MHz 기준으로 CubeMX가 계산 |
| 주소 방식 | 7-bit | |
| Analog Filter / Digital Filter | 켜짐 / 0 | |
| 인터럽트, DMA | 사용 안 함 | |

## I2C 프로토콜

### SPI와 비교

| | SPI | I2C |
|---|---|---|
| 선 | SCK, MOSI, MISO + 센서마다 CS | SCL, SDA |
| 방향 | 전이중 | 반이중 (SDA 하나를 번갈아 사용) |
| 센서 고르기 | CS를 Low로 | START 뒤에 주소를 보냄 |
| 읽기/쓰기 구분 | 레지스터 주소의 맨 앞 비트 (BMP280) | 센서 주소 바로 뒤의 비트 |
| 클록 모드 | CPOL/CPHA 4가지 | 한 가지로 고정 |
| 수신 확인 | 없음 | 바이트마다 ACK |

### 신호

두 선은 **오픈드레인**이다. 칩은 Low로 당기거나 손을 떼기만 하고, High는 풀업 저항이 만든다. 한쪽이라도 당기면 Low이고, 두 칩이 동시에 써도 쇼트가 나지 않는다.

| 신호 | SCL | SDA |
|---|---|---|
| START (S) | High | High → Low |
| STOP (P) | High | Low → High |
| 데이터 비트 | High인 동안 읽음 | SCL이 Low일 때만 바꿈 |
| 대기(idle) | High | High |

- 데이터는 SCL이 High인 동안 바뀌지 않는다. 그래서 그때 SDA가 바뀌면 START나 STOP으로 구분된다.
- START는 비트가 아니라 신호 모양이다. 첫 8비트는 그 뒤에 오는 주소 7비트 + R/W 1비트다.
- STOP 없이 START를 다시 보내는 것이 **반복 START(Sr)** 다. SCL이 Low일 때 SDA를 먼저 올려 두고, SCL이 High가 되면 내린다.

### 주소와 R/W 비트

START 다음 바이트는 모든 센서가 듣고, 주소가 다른 센서는 다음 START까지 나머지를 무시한다. 그래서 데이터 값이 다른 센서의 주소와 같아도 문제없다. 다른 센서로 넘어갈 때도 START와 주소를 다시 보낸다.

| 동작 | R/W | `0x76`일 때 나가는 바이트 |
|---|---|---|
| 쓰기 | 0 | `0x76 << 1` = `0xEC` |
| 읽기 | 1 | `0x76 << 1 \| 1` = `0xED` |

R/W 비트가 다음 바이트를 누가 보낼지 정한다. 센서는 스스로 말을 시작하지 못하므로 SDA를 쓰는 순서가 겹치지 않는다.

### 9번째 비트: ACK / NACK

8비트를 보낸 쪽이 SDA를 놓으면, 받은 쪽이 9번째 클록에서 답한다.

| SDA | 이름 | 뜻 |
|---|---|---|
| Low | ACK | 받았음, 계속 |
| High | NACK | 응답 없음 또는 그만 |

- **주소, 쓰기 데이터 뒤:** 센서가 답한다. 센서가 없으면 아무도 당기지 않아 저절로 NACK가 된다.
- **읽기 데이터 뒤:** 마스터가 답한다. 중간은 ACK, **마지막 바이트는 NACK**다.

마지막에 ACK를 보내면 센서가 다음 바이트를 SDA에 내보낸다. 그 첫 비트가 0이면 SDA가 Low로 잡혀 마스터가 STOP을 만들 수 없다. NACK는 센서에게 SDA를 놓으라고 알리는 정상 신호다.

### 레지스터 쓰기 / 읽기 순서

```
쓰기: S → 주소+W → ACK → 레지스터 번호 → ACK → 데이터 → ACK → P

읽기: S → 주소+W → ACK → 레지스터 번호 → ACK
      → Sr → 주소+R → ACK → 데이터 → ACK → ... → 마지막 데이터 → NACK → P
```

읽기도 처음은 W다. 읽을 레지스터 번호를 센서에 먼저 써 줘야 하기 때문이다.

**BMP280의 연속 전송**

- **읽기:** 레지스터 번호가 자동으로 1씩 증가한다. 기압과 온도(`0xF7`~`0xFC`)는 6바이트를 한 번에 읽어야 같은 측정에서 나온 값이 된다.
- **쓰기:** 자동으로 증가하지 않는다. [번호][값]을 쌍으로 보내거나 하나씩 따로 쓴다.

자동 증가는 I2C 규격이 아니라 센서가 정하는 기능이므로 센서마다 데이터시트를 확인한다.

## STM32 I2C 하드웨어

```
송신: 코드/DMA → TXDR → shift register → SDA
수신: SDA → shift register → RXDR → 코드/DMA
```

- TXDR과 RXDR은 1바이트 버퍼다.
- **clock stretching:** 버퍼 처리가 늦으면 STM32가 SCL을 Low로 잡고 기다린다. 수신은 RXDR을 안 읽었을 때 8번째와 9번째 클록 사이, 송신은 TXDR이 비었을 때 9번째 클록 뒤다.
- **DMA:** 몇 바이트만 읽을 때는 폴링으로 충분하고, OLED처럼 많이 보낼 때 효과가 크다.
- **속도 등급(최댓값):** Standard 100k, Fast 400k, Fast Plus 1M bit/s. 버스에서 가장 느린 장치에 맞춘다.
- **노이즈 필터:** 아날로그는 약 50ns보다 짧은 튐을 없애고, 디지털은 I2CCLK로 세어 없앤다. 통신이 불안하면 필터보다 풀업, 선 길이, GND를 먼저 본다.

RM0440에서 SMBus/PMBus, 자기 주소 2개(OA1/OA2), Stop 모드 깨우기는 STM32를 마스터로 쓰는 이 실습에서는 필요 없다.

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

## 확인 방법

디버그로 실행하고 Live Expressions에 `id`, `ret`, `press`, `temp`를 추가한다. 손가락을 대서 `temp`가 올라가면 정상이다.

| 결과 | 뜻 |
|---|---|
| `HAL_OK`, `id = 0x58` (10진수 88) | 성공 |
| `HAL_OK`, `id = 0x60` | 통신은 성공, 칩이 BME280 |
| `HAL_ERROR` | 응답 없음(NACK). `<< 1`, CSB, SDO(주소), 배선 확인 |
| `HAL_BUSY`, `HAL_TIMEOUT` | SCL이나 SDA가 Low에 묶였을 수 있음. 풀업, 배선 확인 |

**오실로스코프:** CH1은 SCL, CH2는 SDA에 연결하고, SDA Falling 약 1.6V 트리거에 Single로 잡는다. START, 첫 바이트 `1110 1100`(`0xEC`), 9번째 클록의 ACK를 찾는다. 프로브 GND 집게는 보드 GND에만 물린다.

## 남은 작업

- [ ] 배선하고 대기 상태 전압(약 3.3V) 확인
- [ ] 칩 ID `0x58` 읽기
- [ ] raw 값 읽기
- [ ] 오실로스코프로 START와 ACK 확인

## 참고

- NXP UM10204 (I2C-bus specification) 3.1: START/STOP, 바이트 형식, ACK/NACK, 주소
- RM0440 Rev 9, 39.4: I2C 동작(39.4.4), 데이터 전송과 clock stretching(39.4.7), 에러(39.4.17)
- BMP280 데이터시트 BST-BMP280-DS001-11 (Rev 1.14): 인터페이스 선택 5.1, I2C 5.2
- UM2505 Rev 7: Nucleo 커넥터 핀 배치
