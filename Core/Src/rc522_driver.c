/*
 * rc522_driver.c
 *
 *  Created on: 2. pro 2026.
 *      Author: tonim
 */

#include "stm32f4xx.h"
#include "rc522_driver.h"
#include "gpio_driver.h"
#include "spi_driver.h"
#include "stm32f4xx_hal.h"
#include "timer_driver.h"
#include <stddef.h>

#define RC522_CS_PORT  GPIOB
#define RC522_CS_PIN   6U

#define RC522_RST_PORT GPIOB
#define RC522_RST_PIN  10U

#define RC522_TX_CONTROL_REG 0x14U

#define RC522_T_MODE_REG       0x2AU
#define RC522_T_PRESCALER_REG  0x2BU
#define RC522_T_RELOAD_H_REG   0x2CU
#define RC522_T_RELOAD_L_REG   0x2DU

#define RC522_TX_MODE_REG  0x12U
#define RC522_RX_MODE_REG  0x13U
#define RC522_TX_ASK_REG   0x15U
#define RC522_MODE_REG     0x11U

// Communication registers
#define RC522_COMMAND_REG       0x01U
#define RC522_COM_IRQ_REG       0x04U
#define RC522_ERROR_REG         0x06U
#define RC522_FIFO_DATA_REG     0x09U
#define RC522_FIFO_LEVEL_REG    0x0AU
#define RC522_CONTROL_REG       0x0CU
#define RC522_BIT_FRAMING_REG   0x0DU

// RC522 commands
#define RC522_CMD_IDLE          0x00U
#define RC522_CMD_TRANSCEIVE    0x0CU

#define RC522_HOST_TIMEOUT_MS 50U

#define RC522_PICC_REQA 0x26U

#define RC522_PICC_ANTICOLL_CL1 0x93U
#define RC522_PICC_NVB          0x20U
#define RC522_PICC_CT           0x88U

static uint8_t rc522_read_register(uint8_t reg);
static void rc522_write_register(uint8_t reg, uint8_t data);

static void rc522_antenna_on(void);
static void rc522_antenna_off(void);
static void rc522_field_reset(void);

static void rc522_timer_init(void);
static void rc522_communication_init(void);

static uint8_t rc522_transceive(const uint8_t *tx_data, uint8_t tx_len, uint8_t tx_last_bits, uint8_t *rx_data, uint8_t *rx_len, uint8_t *rx_last_bits);

void rc522_init(void)
{
	// Initialize GPIO pins
	gpio_init_output_state(RC522_CS_PORT, RC522_CS_PIN, 1U);
	gpio_init_output_state(RC522_RST_PORT, RC522_RST_PIN, 1U);

	// Hardware reset
	gpio_reset_pin(RC522_RST_PORT, RC522_RST_PIN);
	HAL_Delay(10U);

	gpio_set_pin(RC522_RST_PORT, RC522_RST_PIN);
	HAL_Delay(100U);

	// Configure RC522
	rc522_timer_init();
	rc522_communication_init();
	rc522_antenna_on();
}

static uint8_t rc522_read_register(uint8_t reg)
{
	uint8_t address = ((reg << 1U) & 0x7EU) | 0x80U;

	gpio_reset_pin(RC522_CS_PORT, RC522_CS_PIN);

	spi1_transfer(address);
	uint8_t data = spi1_transfer(0x00U);

	spi1_wait_idle();

	gpio_set_pin(RC522_CS_PORT, RC522_CS_PIN);

	return data;
}

static void rc522_write_register(uint8_t reg, uint8_t data)
{
    uint8_t address = (reg << 1U) & 0x7EU;

    gpio_reset_pin(RC522_CS_PORT, RC522_CS_PIN);

    spi1_transfer(address);
    spi1_transfer(data);

    spi1_wait_idle();

    gpio_set_pin(RC522_CS_PORT, RC522_CS_PIN);
}

static void rc522_antenna_on(void)
{
	uint8_t antenna_register = rc522_read_register(RC522_TX_CONTROL_REG);
	antenna_register |= (3U << 0U);
	rc522_write_register(RC522_TX_CONTROL_REG, antenna_register);
}

static void rc522_timer_init(void)
{
    rc522_write_register(RC522_T_MODE_REG, 0x80U);
    rc522_write_register(RC522_T_PRESCALER_REG, 0xA9U);
    rc522_write_register(RC522_T_RELOAD_H_REG, 0x03U);
    rc522_write_register(RC522_T_RELOAD_L_REG, 0xE8U);
}

static void rc522_communication_init(void)
{
    rc522_write_register(RC522_TX_MODE_REG, 0x00U);
    rc522_write_register(RC522_RX_MODE_REG, 0x00U);
    rc522_write_register(RC522_TX_ASK_REG, 0x40U);
    rc522_write_register(RC522_MODE_REG, 0x3DU);
}

static uint8_t rc522_transceive(const uint8_t *tx_data, uint8_t tx_len, uint8_t tx_last_bits, uint8_t *rx_data, uint8_t *rx_len, uint8_t *rx_last_bits)
{
	if(tx_data == NULL || rx_data == NULL || rx_len == NULL || rx_last_bits == NULL ||
	   tx_len == 0U || tx_len > 64U ||
	   tx_last_bits > 7U || *rx_len == 0U)
	{
		return RC522_INVALID_PARAM;
	}

	uint8_t status = RC522_OK;

	rc522_write_register(RC522_COMMAND_REG, RC522_CMD_IDLE);
	rc522_write_register(RC522_COM_IRQ_REG, 0x7FU);
	rc522_write_register(RC522_FIFO_LEVEL_REG, 0x80U);

	for(unsigned int i = 0; i < tx_len; i++)
	{
		rc522_write_register(RC522_FIFO_DATA_REG, *(tx_data+i));
	}

	rc522_write_register(RC522_BIT_FRAMING_REG, tx_last_bits);

	rc522_write_register(RC522_COMMAND_REG, RC522_CMD_TRANSCEIVE);

	uint8_t framing = rc522_read_register(RC522_BIT_FRAMING_REG);
	framing |= (1U << 7U);
	rc522_write_register(RC522_BIT_FRAMING_REG, framing);

	uint32_t start = tim2_get_ms();

	while (1)
	{
	    uint8_t irq = rc522_read_register(RC522_COM_IRQ_REG);
	    uint32_t now = tim2_get_ms();

	    if (irq & (1U << 0U))
	    {
	    	status = RC522_TIMEOUT;
	        goto cleanup;
	    }

	    if (irq & (1U << 1U))
	    {
	        status = RC522_COMM_ERROR;
	        goto cleanup;
	    }

	    if ((now - start) >= RC522_HOST_TIMEOUT_MS)
	    {
	        status = RC522_TIMEOUT;
	        goto cleanup;
	    }

	    if (irq & ((1U << 4U) | (1U << 5U)))
	    {
	        break;
	    }
	}

	uint8_t error = rc522_read_register(RC522_ERROR_REG);

	if (error & 0xDFU)
	{
	    status = RC522_COMM_ERROR;
	    goto cleanup;
	}

	uint8_t received_data = rc522_read_register(RC522_FIFO_LEVEL_REG);
	uint8_t len = received_data & (0x7F);

	if (len == 0U || len > 64U)
	{
	    status = RC522_COMM_ERROR;
	    goto cleanup;
	}

	if(len > *rx_len)
	{
		status = RC522_BUFFER_TOO_SMALL;
		goto cleanup;
	}

	for(unsigned int i = 0; i < len; i++)
	{
		*(rx_data + i) = rc522_read_register(RC522_FIFO_DATA_REG);
	}

	*rx_len = len;
	*rx_last_bits = rc522_read_register(RC522_CONTROL_REG) & 0x07U;

	cleanup:
	    rc522_write_register(RC522_COMMAND_REG, RC522_CMD_IDLE);
	    rc522_write_register(RC522_BIT_FRAMING_REG, 0x00U);
	    rc522_write_register(RC522_FIFO_LEVEL_REG, 0x80U);

	    return status;
}

uint8_t rc522_request_a(uint8_t *atqa)
{
	if (atqa == NULL)
	{
		return RC522_INVALID_PARAM;
	}

	rc522_field_reset();

	uint8_t command = RC522_PICC_REQA;
    uint8_t rx_len = 2U;
    uint8_t rx_last_bits = 0U;

    uint8_t status = rc522_transceive(&command, 1U, 7U, atqa, &rx_len, &rx_last_bits);

    if (status != RC522_OK)
    {
        return status;
    }

    if (rx_len != 2U || rx_last_bits != 0U)
    {
        return RC522_COMM_ERROR;
    }

    return RC522_OK;
}

uint8_t rc522_read_uid(uint8_t *uid)
{
    if (uid == NULL)
    {
        return RC522_INVALID_PARAM;
    }

    uint8_t command[2] = {
        RC522_PICC_ANTICOLL_CL1,
        RC522_PICC_NVB
    };

    uint8_t response[5];
    uint8_t rx_len = 5U;
    uint8_t rx_last_bits = 0U;

    uint8_t status = rc522_transceive(command, 2U, 0U, response, &rx_len, &rx_last_bits);

    if (status != RC522_OK)
    {
        return status;
    }

    if (rx_len != 5U || rx_last_bits != 0U)
    {
        return RC522_COMM_ERROR;
    }

    uint8_t bcc = response[0] ^ response[1] ^ response[2] ^ response[3];

    if (bcc != response[4])
    {
        return RC522_COMM_ERROR;
    }

    if (response[0] == RC522_PICC_CT)
    {
        return RC522_COMM_ERROR;
    }

    for (unsigned int i = 0; i < 4U; i++)
    {
        uid[i] = response[i];
    }

    return RC522_OK;
}

static void rc522_antenna_off(void)
{
    uint8_t reg = rc522_read_register(RC522_TX_CONTROL_REG);

    reg &= ~(3U << 0U);

    rc522_write_register(RC522_TX_CONTROL_REG, reg);
}

static void rc522_field_reset(void)
{
    rc522_antenna_off();
    HAL_Delay(10U);

    rc522_antenna_on();
    HAL_Delay(10U);
}
