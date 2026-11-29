# STM32F446RE Bare-Metal Firmware

An embedded C firmware project focused on register-level peripheral programming, interrupt-driven communication, and non-blocking application architecture on the STM32F446RE microcontroller.

The project integrates custom peripheral drivers into a modular firmware application without an RTOS. All implemented features have been tested on physical hardware.

## Key Features

- Register-level peripheral drivers using CMSIS
- Interrupt-driven UART with RX and TX ring buffers
- UART command-line interface with input validation
- Non-blocking LED control and configurable blinking
- Asynchronous, interrupt-driven ADC conversions
- Hardware PWM with manual and automatic brightness control
- Timer-based application scheduling
- External interrupts with software button debounce
- UART overflow detection and hardware validation

## Hardware and Development Environment

| Component | Configuration |
|---|---|
| Development board | STM32 NUCLEO-F446RE |
| Microcontroller | STM32F446RE (ARM Cortex-M4) |
| System clock | 84 MHz |
| Language | C |
| IDE | STM32CubeIDE |
| Programming and debugging | On-board ST-LINK |
| Serial interface | USART2, 115200 baud, 8N1 |
| External components | Potentiometer, LED, resistor |

STM32CubeIDE-generated startup and system initialization code are retained, while custom peripheral drivers access hardware registers directly rather than using HAL peripheral APIs.

## Implemented Peripherals

| Peripheral | Implementation |
|---|---|
| GPIO | Output configuration, pin control, bit masks and output state reading |
| USART2 | Interrupt-driven RX/TX, ring buffers, non-blocking transmission and overflow counters |
| TIM2 | 1 ms application time base and non-blocking scheduling |
| EXTI13 | User button interrupt with 30 ms software debounce |
| SysTick | Millisecond timekeeping |
| ADC1 | 12-bit asynchronous analog measurements on PA0 |
| TIM3 | Hardware PWM at 1 kHz on PA6, with configurable duty cycle |

### UART Ring Buffers

| Buffer | Allocated size | Usable capacity |
|---|---:|---:|
| RX | 8 bytes | 7 bytes |
| TX | 128 bytes | 127 bytes |

Both buffers reserve one slot to distinguish between empty and full states.

The transmission API returns the number of bytes accepted into the software buffer. TXE interrupts are disabled when the transmission queue becomes empty.

## Software Architecture

The firmware separates application logic, peripheral drivers, and interrupt handling.

**Application layer**

- `main.c` — Initialization and main application loop
- `led.c` — LED state management and non-blocking blinking
- `cli.c` — Command processing, ADC request management and PWM operating modes

**Driver layer**

- `gpio_driver`
- `uart_driver`
- `timer_driver`
- `exti_driver`
- `systick_driver`
- `adc_driver`
- `pwm_driver`

Interrupt handlers manage hardware events, timing counters, communication buffers and ADC results. Application-level processing takes place in the main loop.

### Main Application Loop

```c
while (1)
{
    led_update();
    cli_process();

    if (exti13_take_press())
    {
        uart2_write_string("Button pressed!\r\n");
    }
}
```

The application uses a cooperative, non-blocking execution model. Hardware peripherals operate independently while interrupt handlers notify the application of completed operations.

## UART Command-Line Interface

Commands are sent through the ST-LINK Virtual COM Port.

| Command | Description |
|---|---|
| `LED ON` | Turn on the on-board LED |
| `LED OFF` | Turn off the on-board LED |
| `BLINK <period>` | Set LED toggle interval (50–10000 ms) |
| `STATUS` | Display the on-board LED operating mode |
| `ADC READ` | Read the ADC value and estimated input voltage |
| `PWM <duty>` | Set PWM duty cycle (0–100%) |
| `PWM AUTO` | Enable potentiometer-based brightness control |

The CLI validates numeric arguments, detects command buffer overflow, and rejects invalid commands.

## ADC-PWM Integration

The external LED supports two operating modes:

- **Manual:** The duty cycle is configured through a UART command, such as `PWM 50`.
- **Automatic:** The potentiometer controls the duty cycle through periodic ADC measurements.

In automatic mode, asynchronous ADC conversions are scheduled every 20 ms using the TIM2 time base.

The 12-bit ADC result is mapped to a PWM duty cycle using integer arithmetic:

```c
uint8_t duty_percent = (adc_value * 100U) / 4095U;
```

The application uses enumerated states to distinguish CLI-requested and automatic ADC conversions, preventing overlapping requests.

A valid manual PWM command disables automatic control. Pending automatic results are discarded if the operating mode has changed.

The on-board LED, UART communication, and user button remain operational during automatic brightness control.

## Hardware Connections

### Potentiometer

| Terminal | NUCLEO connection |
|---|---|
| Outer terminal | 3.3 V |
| Middle terminal (wiper) | A0 / PA0 |
| Outer terminal | GND |

### External LED

Connect an external LED through a 220–330 Ω current-limiting resistor.

```text
D12 (PA6) → Resistor → LED → GND
```

The on-board LED (PA5) and user button (PC13) require no additional wiring.

## Hardware Testing and Validation

Verified on physical NUCLEO-F446RE hardware:

- Interrupt-driven UART reception and transmission
- RX/TX buffer saturation, overflow counting and recovery
- CLI command parsing and invalid input rejection
- Configurable non-blocking LED blinking
- Button interrupt handling and debounce
- ADC measurements across the potentiometer input range
- Manual PWM control, including 0% and 100% duty cycles
- Automatic brightness control and operating mode transitions
- Concurrent operation of multiple peripherals

### UART Buffer Saturation Results

| Test | Attempted bytes | Accepted bytes | Dropped bytes |
|---|---:|---:|---:|
| RX saturation | 10 | 7 | 3 |
| TX saturation | 200 | 127 | 73 |

The observed results matched the usable buffer capacities. The hardware USART overrun counter remained zero during the RX saturation test.

UART transmission critical-section execution time was also investigated using the ARM Cortex-M4 DWT cycle counter.

## Build and Run

1. Clone the repository and import the project into STM32CubeIDE.
2. Connect the external components and the NUCLEO board via USB.
3. Build and flash the firmware using ST-LINK.
4. Open the Virtual COM Port at 115200 baud, 8N1.
5. Send commands terminated by a carriage return or newline.

Example commands:

```text
BLINK 200
STATUS
ADC READ
PWM 50
PWM AUTO
```

Rotate the potentiometer to adjust the external LED brightness. Send a manual PWM command to return to manual control.

## Known Limitations

- UART writes may be partially accepted when the TX buffer is full. Discarded bytes are not automatically retransmitted.
- Long UART critical sections may delay reception interrupt handling.
- Sustained UART traffic and hardware overrun recovery require further validation.
- ADC requests are serialized and may return an `ADC busy` response.
- ADC voltage calculations assume a nominal 3.3 V reference voltage.
- Automatic PWM control currently provides 1% duty cycle resolution.

## Project Structure

```text
Core/
├── Inc/       Application and driver headers
├── Src/       Application and driver implementations
└── Startup/   Microcontroller startup code

Drivers/
├── CMSIS/
└── STM32F4xx_HAL_Driver/
```

## Roadmap

- [ ] SPI peripheral driver
- [ ] I2C peripheral driver
- [ ] DMA-based data transfers
- [ ] Improved error handling and fault diagnostics
- [ ] Additional hardware testing and documentation

## Development Approach

Features are developed incrementally by studying hardware documentation, implementing register-level drivers, testing on physical hardware, evaluating limitations, and tracking changes using Git.
