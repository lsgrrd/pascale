#pragma once
#define SPI_HAS_TRANSACTION
#define SPI_MODE0 0
#define SPI_MODE3 3
struct SPISettings{SPISettings(int,int,int){}};
struct SPIClass{uint8_t transfer(uint8_t){return 0;}uint16_t transfer16(uint16_t){return 0;}void begin(){}void beginTransaction(SPISettings){}void endTransaction(){}void setFrequency(int){}};
extern SPIClass SPI;
