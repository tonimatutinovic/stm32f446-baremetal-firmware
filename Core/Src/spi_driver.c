/*
 * spi_driver.c
 *
 *  Created on: 30. stu 2026.
 *      Author: tonim
 */
#include "stm32f4xx.h"
#include "spi_driver.h"

void spi1_init(void)
{
	// Enable GPIOB and SPI1 peripheral clocks
	RCC->AHB1ENR |= (1U << 1U);   // GPIOBEN
	RCC->APB2ENR |= (1U << 12U);  // SPI1EN

	// Configure PB3 (SCK) in alternate function mode
	GPIOB->MODER &= ~(3U << 6U);
	GPIOB->MODER |= (2U << 6U);

	// Configure PB4 (MISO) in alternate function mode
	GPIOB->MODER &= ~(3U << 8U);
	GPIOB->MODER |= (2U << 8U);

	// Configure PB5 (MOSI) in alternate function mode
	GPIOB->MODER &= ~(3U << 10U);
	GPIOB->MODER |= (2U << 10U);

	// Select AF5 (SPI1) for PB3, PB4 and PB5
	GPIOB->AFR[0] &= ~(15U << 12U);
	GPIOB->AFR[0] |= (5U << 12U);

	GPIOB->AFR[0] &= ~(15U << 16U);
	GPIOB->AFR[0] |= (5U << 16U);

	GPIOB->AFR[0] &= ~(15U << 20U);
	GPIOB->AFR[0] |= (5U << 20U);

	// Configure SCK and MOSI as push-pull outputs
	GPIOB->OTYPER &= ~((1U << 3U) | (1U << 5U));

	// Set medium output speed for SCK and MOSI
	GPIOB->OSPEEDR &= ~(3U << 6U);
	GPIOB->OSPEEDR |= (1U << 6U);

	GPIOB->OSPEEDR &= ~(3U << 10U);
	GPIOB->OSPEEDR |= (1U << 10U);

	// Disable internal pull-up and pull-down resistors
	GPIOB->PUPDR &= ~(3U << 6U);
	GPIOB->PUPDR &= ~(3U << 8U);
	GPIOB->PUPDR &= ~(3U << 10U);

	// Configure SPI1 as master
	SPI1->CR1 |= (1U << 2U);

	// SPI mode 0: clock idle low, sample on first edge
	SPI1->CR1 &= ~(1U << 0U);	// CPHA = 0
	SPI1->CR1 &= ~(1U << 1U);	// CPOL = 0

	// Set baud rate prescaler to 64
	SPI1->CR1 &= ~(7U << 3U);
	SPI1->CR1 |= (5U << 3U);

	// Configure 8-bit data frames, MSB first
	SPI1->CR1 &= ~(1U << 11U);  // DFF = 0
	SPI1->CR1 &= ~(1U << 7U);   // LSBFIRST = 0

	// Configure two-line full-duplex communication
	SPI1->CR1 &= ~(1U << 15U);  // BIDIMODE = 0
	SPI1->CR1 &= ~(1U << 10U);  // RXONLY = 0

	// Enable software NSS management
	SPI1->CR1 |= (1U << 9U);  // SSM = 1
	SPI1->CR1 |= (1U << 8U);  // SSI = 1

	// Enable SPI1 after configuration is complete
	SPI1->CR1 |= (1U << 6U);
}

void spi1_wait_idle(void)
{
	// Wait until SPI communication is complete (BSY = 0)
	while((SPI1->SR & (1U << 7U)) != 0)
	{

	}
}

uint8_t spi1_transfer(uint8_t data)
{
	// Wait until the transmit buffer is empty (TXE = 1)
	while((SPI1->SR & (1U << 1U)) == 0)
	{

	}

	SPI1->DR = data;

	// Wait until received data is available (RXNE = 1)
	while((SPI1->SR & (1U << 0U)) == 0)
	{

	}

	// Read received data and clear RXNE
	// Reading DR also prevents receive buffer overrun
	// during subsequent transfers
	data = SPI1->DR;

	return data;
}
