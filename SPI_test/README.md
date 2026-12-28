# SPI_test

SPI1 **루프백 테스트** 프로젝트. **CubeMX + HAL**, 폴링 방식이다.
MOSI와 MISO를 점퍼선으로 이어, 보낸 값이 그대로 돌아오는지 본다. 센서를 붙이기 전에 MCU 쪽 설정(클록, 핀, SPI)이 맞는지 확인하는 용도다.

다음 단계인 센서 통신은 [SPI_test_one_BMP280](../SPI_test_one_BMP280) 참고.

## 배선

| 연결 | STM32 핀 | Nucleo 표기 |
|---|---|---|
| MOSI ↔ MISO | PA7 ↔ PA6 | D11 ↔ D12 |

SCK(PA5, D13)와 CS(PA4, PC4)는 연결하지 않아도 된다. 센서를 붙일 때는 이 점퍼선을 뺀다.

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
| High Speed Clock (HSE) | Disable | **Crystal/Ceramic Resonator** | PF0, PF1을 HSE용으로 예약. 지금 클록은 HSI를 쓰므로 실제로는 동작하지 않음 |

**System Core → GPIO**

| 핀 | 항목 | 기본값 | 설정값 | 이유 |
|---|---|---|---|---|
| PA4 | 모드 | 미사용 | **GPIO_Output** | 센서 1 CS |
| PA4 | GPIO output level | Low | **High** | CS는 Active Low라서 평소에 High |
| PA4 | Maximum output speed | Low | **Medium** | |
| PA4 | User Label | 없음 | **CS1** | 코드에서 `CS1_Pin`, `CS1_GPIO_Port`로 사용 |
| PC4 | 모드 | 미사용 | **GPIO_Output** | 센서 2 CS 자리 |
| PC4 | GPIO output level | Low | **High** | PA4와 같음 |
| PC4 | User Label | 없음 | **CS2** | 코드에서 `CS2_Pin`, `CS2_GPIO_Port`로 사용 |

**Connectivity → SPI1**

| 항목 | 기본값 | 설정값 | 이유 |
|---|---|---|---|
| Mode | Disable | **Full-Duplex Master** | PA5(SCK), PA6(MISO), PA7(MOSI)이 배정됨 |
| Data Size | 4 Bits | **8 Bits** | 1바이트 단위로 통신 |
| Prescaler | 2 | **256** | 170MHz / 256 = 약 0.66MHz |
| NSSP Mode | Enabled | **Disabled** | CS를 GPIO로 직접 제어하므로 NSS 펄스가 필요 없음 |

**Connectivity → LPUART1**

| 항목 | 기본값 | 설정값 | 이유 |
|---|---|---|---|
| Mode | Disable | **Asynchronous** | PA2(TX), PA3(RX). 이 테스트 코드에서는 쓰지 않음 |
| Baud Rate | 209700 | **115200** | |
| Fifo Mode | Disable | **Enable** | |
| NVIC Settings → LPUART1 global interrupt | 꺼짐 | **켜짐** | 우선순위 0 |

### 2. Clock Configuration

| 항목 | 기본값 | 설정값 |
|---|---|---|
| HSE 입력 주파수 | 8MHz | **24MHz** (지금은 쓰지 않음) |
| PLLM | /1 | **/4** |
| PLLN | ×8 | **×85** |
| System Clock Mux | HSI | **PLLCLK** |

HSI 16MHz / 4 × 85 / 2(PLLR) = **170MHz** = SYSCLK = HCLK = PCLK1 = PCLK2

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

- **PLL Source:** HSI, **PLLR:** /2, **AHB/APB Prescaler:** /1
- **SPI1:** MSB First, CPOL Low / CPHA 1 Edge (모드 0), NSS Software, CRC 끔
- **LPUART1:** 8 bit, Parity None, 1 stop
- **SPI1 인터럽트, DMA:** 사용 안 함

PA4, PC4는 다음 단계인 센서 통신을 위해 잡아 둔 핀이고 이 테스트에서는 쓰지 않는다.

## 코드 (`Core/Src/main.c`)

`tx`를 0부터 127까지 1씩 늘리며 1초마다 1바이트를 보내고, 동시에 들어온 값을 `rx`에 받는다. 127 다음은 0으로 돌아간다.

```c
HAL_SPI_TransmitReceive(&hspi1, &tx, &rx, 1, 100);  // 핸들, 보낼 주소, 받을 주소, 개수, 타임아웃(ms)
```

SPI는 클록 8번 동안 1바이트가 나가면서 동시에 1바이트가 들어온다. 그래서 송신과 수신을 한 함수로 처리한다.

## 확인 방법

`HAL_SPI_TransmitReceive()` 바로 다음 줄(`if (tx >= 127)`)에 브레이크포인트를 걸고 Variables 창에서 `tx`와 `rx`를 비교한다.

| 상태 | 결과 |
|---|---|
| 점퍼선 연결 | `rx == tx` |
| 점퍼선 제거 | `rx`가 `tx`를 따라가지 않음 |

- 그 아래에서 멈추면 `tx`가 이미 1 늘어난 뒤라 `rx`가 1 작게 보인다. 오류가 아니다.
- `tx`, `rx`는 `main()`의 지역 변수라 Live Expressions에는 나오지 않는다. 멈추지 않고 보려면 전역 변수로 옮긴다.
- 점퍼선을 뺐을 때도 확인해야 값이 정말 선을 거쳐 돌아온 것인지 알 수 있다.

## 한계

루프백은 보내는 쪽과 받는 쪽이 같은 설정을 쓰므로, 다음은 확인되지 않는다. 실제 센서와 통신해야 알 수 있다.

- SPI 모드(CPOL/CPHA)가 상대 칩과 맞는지
- CS 동작
- SCK 핀의 실제 출력
