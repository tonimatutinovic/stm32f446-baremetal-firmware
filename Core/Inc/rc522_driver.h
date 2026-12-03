/*
 * rc522_driver.h
 *
 *  Created on: 2. pro 2026.
 *      Author: tonim
 */

#ifndef INC_RC522_DRIVER_H_
#define INC_RC522_DRIVER_H_

#include <stdint.h>

#define RC522_OK                0U
#define RC522_TIMEOUT           1U
#define RC522_COMM_ERROR        2U
#define RC522_BUFFER_TOO_SMALL  3U
#define RC522_INVALID_PARAM     4U

void rc522_init(void);

uint8_t rc522_request_a(uint8_t *atqa);
uint8_t rc522_read_uid(uint8_t *uid);

#endif /* INC_RC522_DRIVER_H_ */
