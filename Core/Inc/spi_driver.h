/*
 * spi_driver.h
 *
 *  Created on: 30. stu 2026.
 *      Author: tonim
 */

#ifndef INC_SPI_DRIVER_H_
#define INC_SPI_DRIVER_H_

void spi1_init(void);
uint8_t spi1_transfer(uint8_t data);
void spi1_wait_idle(void);

#endif /* INC_SPI_DRIVER_H_ */
