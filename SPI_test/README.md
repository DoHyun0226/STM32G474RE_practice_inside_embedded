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

- **Clock:** PLL Source = HSI(16MHz), SYSCLK = HCLK = 170MHz
- **SPI1:** Full-Duplex Master, **8 bit**, MSB First, CPOL Low / CPHA 1 Edge (모드 0), NSS Software
- **Prescaler:** 256 → 170MHz / 256 = 약 0.66MHz
- **GPIO:** PA4(`CS1`), PC4(`CS2`) Output, 초기 출력 High (이 테스트에서는 쓰지 않음)
- DMA, SPI 인터럽트는 쓰지 않는다.

G4의 CubeMX는 Data Size 기본값이 4 Bits라서 8 Bits로 직접 바꿔야 한다.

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
