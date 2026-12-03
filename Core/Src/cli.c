/*
 * cli.c
 *
 *  Created on: 24. stu 2026.
 *      Author: tonim
 */

#include "cli.h"
#include "uart_driver.h"
#include "led.h"
#include "adc_driver.h"
#include "pwm_driver.h"
#include "timer_driver.h"
#include "rc522_driver.h"

#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>

typedef enum
{
    ADC_IDLE,
    ADC_REQUEST_CLI,
    ADC_REQUEST_PWM
} AdcRequest;

typedef enum
{
    PWM_MANUAL,
    PWM_AUTO
} PwmMode;

static char command[16];
static uint8_t command_index = 0U;
static uint8_t command_overflow = 0U;

static AdcRequest adc_request = ADC_IDLE;

static PwmMode pwm_mode = PWM_MANUAL;
static uint32_t last_conversion_ms = 0U;

void cli_init(void) {
	command_index = 0U;
	command_overflow = 0U;
}

static void cli_execute_command(void) {
	if (strcmp(command, "LED ON") == 0) {
		led_on();
		uart2_write_string("\r\nLED turned ON\r\n");
	} else if (strcmp(command, "LED OFF") == 0) {
		led_off();
		uart2_write_string("\r\nLED turned OFF\r\n");
	} else if (strncmp(command, "BLINK ", 6) == 0) {
		char *number_text = &command[6];
		char *endptr;

		errno = 0;
		unsigned long period = strtoul(number_text, &endptr, 10);

		if (*number_text >= '0' && *number_text <= '9' && endptr != number_text
				&& *endptr == '\0' &&
				errno != ERANGE && period >= 50U && period <= 10000U) {
			led_blink((uint32_t) period);

			char response[64];

			snprintf(response, sizeof(response),
					"\r\nBlinking every %lu ms\r\n", period);

			uart2_write_string(response);
		} else {
			uart2_write_string("\r\nInvalid blink period\r\n");
		}
	} else if (strcmp(command, "STATUS") == 0) {
		if (led_get_mode() == LED_MODE_ON) {
			uart2_write_string("\r\nLED is ON\r\n");
		} else if (led_get_mode() == LED_MODE_OFF) {
			uart2_write_string("\r\nLED is OFF\r\n");
		}
		else {
			char response[64];
			snprintf(response, sizeof(response),
					"\r\nLED is BLINKING every %lu ms\r\n",
					(unsigned long) led_get_period());
			uart2_write_string(response);
		}
	} else if (strcmp(command, "ADC READ") == 0) {
		if(adc_request == ADC_IDLE)
		{
			adc_request = ADC_REQUEST_CLI;
			adc1_start_conversion();
		}
		else
		{
			uart2_write_string("\r\nADC busy\r\n");
		}
	} else if (strcmp(command, "PWM AUTO") == 0){
	    pwm_mode = PWM_AUTO;
	    uart2_write_string("\r\nPWM automatic mode enabled\r\n");
	}else if (strncmp(command, "PWM ", 4) == 0) {
		char *number_text = &command[4];
		char *endptr;

		errno = 0;
		unsigned long duty_percent = strtoul(number_text, &endptr, 10);

		if (*number_text >= '0' && *number_text <= '9' && endptr != number_text
				&& *endptr == '\0' &&
				errno != ERANGE && duty_percent <= 100U) {

			pwm_mode = PWM_MANUAL;
			pwm_set_duty((uint8_t)duty_percent);

			char response[64];

			snprintf(response, sizeof(response),
					"\r\nPWM duty cycle: %lu%%\r\n", duty_percent);

			uart2_write_string(response);
		} else {
			uart2_write_string("\r\nInvalid duty cycle percentage\r\n");
		}
	}else if (strcmp(command, "RFID READ") == 0)
	{
	    uint8_t atqa[2];
	    uint8_t uid[4];

	    uint8_t status = rc522_request_a(atqa);

	    if (status == RC522_OK)
	    {
	        status = rc522_read_uid(uid);
	    }

	    if (status == RC522_OK)
	    {
	        char message[32];

	        snprintf(message, sizeof(message), "\r\nUID: %02X:%02X:%02X:%02X\r\n", (unsigned int)uid[0], (unsigned int)uid[1], (unsigned int)uid[2], (unsigned int)uid[3]);

	        uart2_write_string(message);
	    }
	    else if (status == RC522_TIMEOUT)
	    {
	        uart2_write_string("RFID timeout\r\n");
	    }
	    else
	    {
	        uart2_write_string("RFID error\r\n");
	    }
	}else {
		uart2_write_string("\r\nUnknown command!\r\n");
	}

}

void cli_process(void) {
	char c;

	if (uart2_read_available(&c) == 1U) {
		if (c == '\r' || c == '\n') {
			command[command_index] = '\0';
			if (command_overflow == 1U) {
				uart2_write_string("\r\nCommand too long\r\n");
			} else if (command_index > 0U) {
				cli_execute_command();
			}
			command_index = 0U;
			command_overflow = 0U;
		}

		else if (command_index < sizeof(command) - 1U) {
			command[command_index] = c;
			command_index++;
		} else {
			command_overflow = 1U;
		}

		uart2_write_char(c);

	}

	if(adc_request != ADC_IDLE)
	{
		uint16_t adc_value;

		if(adc1_read_available(&adc_value))
		{
			if(adc_request == ADC_REQUEST_CLI)
			{

			char response[64];

			uint16_t adc_voltage = ((uint32_t)adc_value * 3300) / 4095;

			snprintf(response, sizeof(response),
					"\r\nADC value: %u\r\nVoltage: %u mV\r\n", (unsigned int)adc_value, (unsigned int)adc_voltage);

			uart2_write_string(response);
			}
			else if(adc_request == ADC_REQUEST_PWM && pwm_mode == PWM_AUTO)
			{
				uint8_t duty_percent = (adc_value * 100U) / 4095U;
				pwm_set_duty(duty_percent);
			}

			adc_request = ADC_IDLE;
		}
	}

	uint32_t now = tim2_get_ms();
	if(pwm_mode == PWM_AUTO && adc_request == ADC_IDLE && (now - last_conversion_ms) >= 20U)
	{
		adc_request = ADC_REQUEST_PWM;
		adc1_start_conversion();
		last_conversion_ms = now;
	}

}
