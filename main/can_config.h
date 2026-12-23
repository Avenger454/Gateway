#pragma once
#define CAN_TWAI_TX 4
#define CAN_TWAI_RX 5
#define CAN_SPI_CS 10
#define CAN_SPI_MOSI 11
#define CAN_SPI_SCK 12
#define CAN_SPI_MISO 13
#define CAN_SPI_INT 14
#define CAN_SPI_CS1 15
#define CAN_SPI_INT1 16
#define CAN_TWAI_ENABLED 1
#define CAN_MCP2515_ENABLED 1

/* Assigned logical networks; preserve physical GPIO wiring and receive-only boot. */
#define CAN_DASH_BUS 1u
#define CAN_MS3_BUS 2u
#define CAN_TCU_BUS 3u
