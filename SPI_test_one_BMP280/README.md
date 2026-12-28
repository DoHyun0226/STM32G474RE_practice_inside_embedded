# SPI_test_one_BMP280

SPI1로 BMP280(기압·온도 센서) 한 개와 통신하는 프로젝트. **CubeMX + HAL**, 폴링 방식이다.
센서를 리셋하고 측정을 시작시킨 뒤, 기압과 온도의 raw 값(20비트)을 0.5초마다 읽는다.

아직 보정 전 값이라 Pa, ℃가 아니다.

## 배선

모듈은 6핀 GY-BME/BMP280. 핀 이름이 I2C 기준으로 적혀 있다.

![BMP280 SPI 배선도](실험_사진/배선도.svg)

| 모듈 핀 | SPI 역할 | STM32 핀 | Nucleo 표기 |
|---|---|---|---|
| VCC | 전원 | 3.3V (5V 금지) | 3V3 |
| GND | GND | GND | GND |
| SCL | SCK | PA5 | D13 |
| SDA | MOSI (센서 입력, SDI) | PA7 | D11 |
| CSB | CS (Active Low) | PA4 (`CS1`) | A2 |
| SDO | MISO (센서 출력) | PA6 | D12 |

- 글씨가 모듈 뒷면에만 있어서, 센서가 위로 오게 꽂으면 핀 순서가 좌우로 뒤집혀 보인다.
- 배선도의 선 색은 신호를 구분하려고 정한 것이라 사진 속 점퍼선 색과 다르다.
- `CS2`(PC4)는 센서를 하나 더 붙일 때를 위해 잡아 둔 핀이고 지금은 쓰지 않는다.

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
| PC4 | 모드 | 미사용 | **GPIO_Output** | 센서 2 CS 자리. 지금은 쓰지 않음 |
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

[SPI_test](../SPI_test)와 `.ioc` 설정이 같다(프로젝트 이름만 다름).

## BMP280 SPI 규칙

첫 바이트의 맨 앞 비트가 RW이고, 나머지 7비트가 레지스터 주소다.

| 동작 | 맨 앞 비트 | 보내는 값 | 예 |
|---|---|---|---|
| 읽기 | 1 | 데이터시트 주소 그대로 | `0xF7` → `0xF7` |
| 쓰기 | 0 | 주소 `& 0x7F` | `0xF4` → `0x74` |

- CS를 Low로 내리면 통신 시작, High로 올리면 끝난다.
- **읽기:** 주소를 한 번만 보내면 다음 주소로 자동 증가한다. 주소를 보내고 데이터를 다 받을 때까지 CS를 Low로 유지한다.
- **쓰기:** 자동 증가하지 않으므로 [주소][값]을 쌍으로 보낸다.
- 모드 0과 모드 3을 지원한다. 센서가 CS 하강 후의 SCK 값을 보고 알아서 구분한다.

### 사용한 레지스터

| 주소 | 이름 | 용도 |
|---|---|---|
| `0xE0` | reset | `0xB6`을 쓰면 소프트 리셋 |
| `0xF4` | ctrl_meas | 오버샘플링, 동작 모드 |
| `0xF7`~`0xF9` | press | 기압 raw 값 (MSB, LSB, XLSB) |
| `0xFA`~`0xFC` | temp | 온도 raw 값 (MSB, LSB, XLSB) |

`ctrl_meas = 0x2B`

| 비트 | 이름 | 값 | 뜻 |
|---|---|---|---|
| 7:5 | osrs_t | `001` | 온도 오버샘플링 ×1 |
| 4:2 | osrs_p | `010` | 기압 오버샘플링 ×2 |
| 1:0 | mode | `11` | Normal 모드 (계속 측정) |

리셋 직후에는 Sleep 모드라서 `ctrl_meas`를 써야 측정이 시작된다.

## 코드 구성 (`Core/Src/main.c`)

| 함수 | 내용 |
|---|---|
| `BMP_Init()` | 리셋 → 10ms 대기 → `0xF4`에 `0x2B` 쓰기 → 10ms 대기. `MX_SPI1_Init()` 다음에 호출 |
| `get_BMP(&press, &temp)` | `0xF7`부터 6바이트를 한 번에 읽어 20비트 값 두 개로 합침 |
| `sel_CS1()` / `desel_CS1()` | CS1 Low / High (`CS2`도 같은 구조) |

20비트 값은 8 + 8 + 4비트로 나뉘어 MSB부터 온다. 8비트씩 밀어 넣고, 마지막에 안 쓰는 4비트를 버린다.

```c
for (int i = 0; i < 3; i++)
{
	p = (p << 8) | BMP_buf[i];
	t = (t << 8) | BMP_buf[i + 3];
}
*press = p >> 4;
*temp  = t >> 4;
```

6바이트를 한 번에 읽어야 같은 측정에서 나온 기압과 온도가 짝이 맞는다.

## 확인 방법과 결과

디버그로 실행하고 Live Expressions에 `press`, `temp`를 추가한다.

- 읽은 값 예: `press = 341704`, `temp = 517296`
- 손가락을 약 10초 대면 `temp`가 10000 정도 올라간다.
- `press`는 8의 배수(17비트), `temp`는 16의 배수(16비트)로 나와 오버샘플링 설정(×2, ×1)의 분해능과 맞는다.
- raw `press`는 온도의 영향도 받으므로 이 값만으로 기압 변화를 판단할 수 없다.

![Live Expressions에서 읽은 press, temp](실험_사진/20261227_Live_Expressions_press_temp.png)

### 값이 고정될 때

| 값 | 의심할 것 |
|---|---|
| `1048575` (`0xFFFFF`) | MISO가 계속 High. 배선, 접촉 |
| `0` | MISO가 계속 Low 또는 연결 안 됨 |
| `524288` (`0x80000`) | 리셋 초기값. 통신은 되지만 측정이 시작되지 않음 |

## 겪은 문제

**`press`, `temp`가 둘 다 `1048575`로 고정:** SDA와 SDO를 서로 바꿔 꽂은 것이 원인이었다. D11과 D12를 맞바꾸니 정상 값이 나왔다.

## 실험 사진

| 브레드보드 배선 | 모듈 뒷면 핀 이름 |
|---|---|
| ![브레드보드에 꽂은 BMP280](실험_사진/20261227_BMP280_브레드보드_배선.jpg) | ![모듈 뒷면의 핀 이름](실험_사진/20261227_BMP280_모듈_뒷면_핀이름.jpg) |

아래는 D11과 D12가 바뀌어 있던 **수정 전** 사진이다. 브레드보드 사진도 이때 찍었다. 올바른 연결은 위 배선도를 따른다.

![D11, D12 수정 전 Nucleo 배선](실험_사진/20261227_NUCLEO_배선_D11_D12_수정전.jpg)

## 남은 작업

- [ ] 칩 ID(`0xD0`, BMP280이면 `0x58`) 읽기
- [ ] 보정 계수(`0x88`~`0x9F`, LSB 먼저)를 읽고 보정 공식을 적용해 ℃, Pa로 변환
- [ ] UART로 값 출력
- [ ] 로직 애널라이저로 SPI 파형 확인

## 참고

- BMP280 데이터시트 BST-BMP280-DS001-11 (Rev 1.14): 메모리 맵 4.2, SPI 5.3, 보정 공식 3.11.3
