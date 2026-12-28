# SPI_test_two_BMP280

SPI1 버스 하나에 BMP280(기압·온도 센서) **두 개**를 연결하고, CS 핀으로 골라 읽는 프로젝트. **CubeMX + HAL**, 폴링 방식이다.
두 센서의 기압과 온도 raw 값(20비트)을 0.5초마다 읽는다. 아직 보정 전 값이라 Pa, ℃가 아니다.

센서 한 개로 만든 이전 단계와 BMP280의 SPI 규칙, 레지스터 설명은 [SPI_test_one_BMP280](../SPI_test_one_BMP280) 참고.

**현재 상태:** 센서 하나는 정상으로 읽히고, 다른 하나는 핀 헤더가 제대로 납땜되지 않아 읽히지 않는 것으로 보인다(재납땜 전). 아래 [겪은 문제](#겪은-문제) 참고.

## 배선

SCK, MOSI, MISO, 전원은 두 센서가 같이 쓰고 **CS만 따로** 연결한다.

![BMP280 두 개 SPI 배선도](실험_사진/배선도.svg)

| 모듈 핀 | SPI 역할 | 센서 1 | 센서 2 |
|---|---|---|---|
| VCC | 전원 | 3.3V (5V 금지) | 3.3V (5V 금지) |
| GND | GND | GND | GND |
| SCL | SCK | PA5 (D13) | PA5 (D13) |
| SDA | MOSI (센서 입력, SDI) | PA7 (D11) | PA7 (D11) |
| SDO | MISO (센서 출력) | PA6 (D12) | PA6 (D12) |
| CSB | CS (Active Low) | **PA4** (`CS1`, A2) | **PC4** (`CS2`, D1) |

배선도의 선 색은 신호를 구분하려고 정한 것이라 사진 속 점퍼선 색과 다르다.

## CubeMX 설정

`.ioc`를 CubeMX 6.18.1의 기본값과 비교해, 기본값에서 바뀐 항목을 모두 적었다. MCU는 STM32G474RET6, 펌웨어 패키지는 STM32Cube FW_G4 V1.6.3이다.

### 1. Pinout & Configuration

**System Core → SYS**

| 항목 | 기본값 | 설정값 | 이유 |
|---|---|---|---|
| Debug | Disable | **Serial Wire** | PA13(SWDIO), PA14(SWCLK)를 디버그용으로 예약 |

**System Core → RCC**

| 항목 | 기본값 | 설정값 | 이유 |
|---|---|---|---|
| High Speed Clock (HSE) | Disable | **Crystal/Ceramic Resonator** | PF0, PF1을 HSE용으로 사용. PLL의 입력 클록 |

**System Core → GPIO**

| 핀 | 항목 | 기본값 | 설정값 | 이유 |
|---|---|---|---|---|
| PA4 | 모드 | 미사용 | **GPIO_Output** | 센서 1 CS |
| PA4 | GPIO output level | Low | **High** | CS는 Active Low라서 평소에 High |
| PA4 | Maximum output speed | Low | **Medium** | |
| PA4 | User Label | 없음 | **CS1** | 코드에서 `CS1_Pin`, `CS1_GPIO_Port`로 사용 |
| PC4 | 모드 | 미사용 | **GPIO_Output** | 센서 2 CS |
| PC4 | GPIO output level | Low | **High** | PA4와 같음 |
| PC4 | User Label | 없음 | **CS2** | 코드에서 `CS2_Pin`, `CS2_GPIO_Port`로 사용 |

**Connectivity → SPI1**

| 항목 | 기본값 | 설정값 | 이유 |
|---|---|---|---|
| Mode | Disable | **Full-Duplex Master** | PA5(SCK), PA6(MISO), PA7(MOSI)이 배정됨 |
| Data Size | 4 Bits | **8 Bits** | 1바이트 단위로 통신 |
| Prescaler | 2 | **256** | 170MHz / 256 = 약 0.66MHz. BMP280은 최대 10MHz지만 점퍼선이라 느리게 시작 |
| NSSP Mode | Enabled | **Disabled** | CS를 GPIO로 직접 제어하므로 NSS 펄스가 필요 없음 |

**Connectivity → LPUART1**

| 항목 | 기본값 | 설정값 | 이유 |
|---|---|---|---|
| Mode | Disable | **Asynchronous** | PA2(TX), PA3(RX). 아직 코드에서 쓰지 않음 |
| Baud Rate | 209700 | **115200** | |
| Fifo Mode | Disable | **Enable** | |
| NVIC Settings → LPUART1 global interrupt | 꺼짐 | **켜짐** | 우선순위 0 |

### 2. Clock Configuration

| 항목 | 기본값 | 설정값 |
|---|---|---|
| HSE 입력 주파수 | 8MHz | **24MHz** |
| PLL Source Mux | HSI | **HSE** |
| PLLM | /1 | **/6** |
| PLLN | ×8 | **×85** |
| System Clock Mux | HSI | **PLLCLK** |

HSE 24MHz / 6 × 85 / 2(PLLR) = **170MHz** = SYSCLK = HCLK = PCLK1 = PCLK2

### 3. Project Manager

| 항목 | 설정값 |
|---|---|
| Toolchain / IDE | STM32CubeIDE |
| Copy only the necessary library files | 선택 |
| Generate peripheral initialization as a pair of '.c/.h' files per peripheral | 켜짐. `spi.c`, `usart.c`, `gpio.c`가 따로 생김 |
| Backup previously generated files when re-generating | 켜짐 |
| Keep User Code when re-generating | 켜짐 |

이 표는 기본값과의 비교 없이 현재 값만 적은 것이다.

### 기본값 그대로 둔 것

- **PLLR:** /2, **AHB/APB Prescaler:** /1
- **SPI1:** MSB First, CPOL Low / CPHA 1 Edge (모드 0), NSS Software, CRC 끔
- **LPUART1:** 8 bit, Parity None, 1 stop
- **SPI1 인터럽트, DMA:** 사용 안 함

[SPI_test_one_BMP280](../SPI_test_one_BMP280)과 다른 것은 클록뿐이다. one은 PLL Source가 HSI, PLLM이 /4이고 최종 속도는 170MHz로 같다.

## 코드 구성 (`Core/Src/main.c`)

| 함수 | 내용 |
|---|---|
| `BMP_Init()` | 센서마다 리셋 → 10ms 대기 → 측정 시작 → 10ms 대기. `CS1_EN`, `CS2_EN`이 정의된 센서만 초기화 |
| `get_BMP(&press, &temp, CS_num)` | `CS_num` 센서에서 6바이트를 한 번에 읽어 20비트 값 두 개로 합침 |
| `sel_CS(CS_num)` / `desel_CS(CS_num)` | 해당 센서의 CS를 Low / High로 |

```c
get_BMP(&CS1_press, &CS1_temp, CS1);
get_BMP(&CS2_press, &CS2_temp, CS2);
```

- one의 `sel_CS1()`, `sel_CS2()`를 `sel_CS(CS_num)` 하나로 합쳐서, 같은 함수로 두 센서를 읽는다.
- `CS1`은 GPIOA, `CS2`는 GPIOC라서 함수 안에서 포트와 핀을 함께 고른다.
- MISO를 같이 쓰므로 한 번에 한 센서만 CS를 Low로 내린다.

## 확인 방법과 결과

디버그로 실행하고 Live Expressions에 `CS1_press`, `CS1_temp`, `CS2_press`, `CS2_temp`를 추가한다.

두 센서의 위치를 바꾸기 전 결과다.

| 센서 | press | temp | 결과 |
|---|---|---|---|
| CS1 | 0 | 0 | 읽히지 않음 |
| CS2 | 339128 | 520656 | 정상 |

![CS1은 0, CS2는 정상으로 읽힌 Live Expressions](실험_사진/20261228_Live_Expressions_CS1_0.png)

## 겪은 문제

**센서 하나만 `press`, `temp`가 0으로 고정**

1. CS2 센서는 정상으로 읽혔다. 같이 쓰는 SCK, MOSI, MISO와 SPI 설정은 문제가 없다.
2. 두 센서의 위치를 서로 바꿔 꽂았는데, **원래 읽히던 센서만 계속 읽혔다.** 문제가 자리가 아니라 센서를 따라갔으므로 CS 배선과 코드도 문제가 아니다.
3. 남는 것은 읽히지 않는 **모듈 자체**다. 이 모듈은 납이 잘 녹지 않고 뭉쳐서, 핀 헤더를 제대로 납땜하지 못하고 끼우기만 한 상태였다. 핀과 패드의 접촉 불량이 가장 유력한 원인이다. 아직 다시 납땜해서 확인하지는 않았다.

## 실험 사진

| 브레드보드 배선 | 전체 |
|---|---|
| ![BMP280 두 개를 꽂은 브레드보드](실험_사진/20261228_BMP280_2개_브레드보드_배선.jpg) | ![보드와 브레드보드 전체](실험_사진/20261228_전체_배선.jpg) |

| 옆면 1 | 옆면 2 |
|---|---|
| ![브레드보드 옆면 1](실험_사진/20261228_브레드보드_옆면1.jpg) | ![브레드보드 옆면 2](실험_사진/20261228_브레드보드_옆면2.jpg) |

![Nucleo 쪽 배선](실험_사진/20261228_NUCLEO_배선.jpg)

## 남은 작업

- [ ] 읽히지 않는 모듈의 핀 헤더를 다시 납땜하고 확인
- [ ] 두 센서가 모두 읽히면 한쪽에만 손가락을 대서 값이 따로 움직이는지 확인
