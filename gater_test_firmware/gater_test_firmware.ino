#include "driver/i2s.h"
#include <driver/i2s.h> 

#include <SPI.h>

#define CMX_CS_PIN 5 

#define I2S_PORT I2S_NUM_0
#define MCLK_PIN 0

#define HOOK_PIN 15
#define LED 2
i2s_chan_handle_t tx_chan;

void setup() {
  Serial.begin(115200);

  pinMode(HOOK_PIN, OUTPUT);  
  digitalWrite(HOOK_PIN, LOW);  

  pinMode(LED, OUTPUT);
  digitalWrite(LED, LOW);

  Serial.println("Starting 6.144 MHz clock...");

  delay(100);

  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = 48000,                        // 48 kHz audio rate
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
    .communication_format = I2S_COMM_FORMAT_I2S,
    .intr_alloc_flags = 0,
    .dma_buf_count = 8,
    .dma_buf_len = 64,
    .use_apll = true,                            /
    .tx_desc_auto_clear = true,
    .fixed_mclk = 6144000                        // Force MCLK = 6.144 MHz
  };

  i2s_pin_config_t pins = {
    .bck_io_num = -1,                            // No BCLK
    .ws_io_num = -1,                             // No LRCK
    .data_out_num = -1,                          // No data
    .data_in_num = I2S_PIN_NO_CHANGE,
    // .mck_io_num = MCLK_PIN                       // Route MCLK to GPIO0
  };

  // Install and start I2S driver
  i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_PORT, &pins);

  // Set I2S clocking to 48k stereo 16-bit, ensures correct dividers
  i2s_set_clk(I2S_PORT, 48000, I2S_BITS_PER_SAMPLE_16BIT, I2S_CHANNEL_STEREO);

  delay(20);

  Serial.println("connecting to cmx");

  SPI.begin(18, 19, 23, 5);
  pinMode(CMX_CS_PIN, OUTPUT);
  digitalWrite(CMX_CS_PIN, HIGH);

  cbusReset();

  delay(20);

  // Step 3: Power-up + Reset bits set
  uint16_t ctrl = (1 << 8) | (1 << 7); // b8=1 (powerup), b7=1 (reset)
  printBits(ctrl);
  cbusWrite16(0xE0, ctrl);

  delay(100); // Hold for at least 20ms

  // Step 4: Clear reset bit, keep powerup bit
  ctrl = (1 << 8); // b8=1, b7=0
  cbusWrite16(0xE0, ctrl);
  Serial.println("done connecting to cmx");

  delay(100);

  uint16_t status = readStatus();
  Serial.print("Status Register: 0x");
  Serial.println(status, HEX);



}

void offHook() {
  digitalWrite(HOOK_PIN, HIGH);
  digitalWrite(LED, HIGH);
}

void onHook() {
  digitalWrite(HOOK_PIN, LOW);
  digitalWrite(LED, LOW);
}

uint16_t readStatus() {
  uint16_t value;

  digitalWrite(CMX_CS_PIN, LOW);
  SPI.transfer(0xE6);                 // Send the address byte
  uint8_t highByte = SPI.transfer(0); // Read MSB
  uint8_t lowByte  = SPI.transfer(0); // Read LSB
  digitalWrite(CMX_CS_PIN, HIGH);

  value = (highByte << 8) | lowByte;
  return value;
}

void playDTMF(char toneChar)
{
  uint8_t symbol = dtmfSymbolFromChar(toneChar);
  if (symbol == 0xFF)
    return; // invalid tone

  uint16_t reg = 0;
  reg |= (0b0001 << 12);  // TX mode = DTMF
  reg |= (0b111 << 9);    // TX level = 0 dB
  reg |= (0 << 8);        // Reserved bit
  reg |= (0b000 << 5);    // DTMF twist = 0
  reg |= (1 << 4);        // Tone enable
  reg |= (symbol & 0x0F); // DTMF symbol

  // uint16_t test = 0x1E11;
  printBits(reg);

  // Serial.println('0x1E11');
  cbusWrite16(0xE1, reg);

}

void printBits(uint16_t value) {
  for (int i = 15; i >= 0; i--) {
    Serial.print((value >> i) & 1);
    if (i % 4 == 0) Serial.print(" ");  // optional: add space every 4 bits
  }
  Serial.println();
}


void playDTMF(char toneChar, uint16_t duration_ms)
{
  playDTMF(toneChar);
  delay(20);
  uint16_t status = readStatus();
  Serial.print("Status Register: 0x");
  Serial.println(status, HEX);
  delay(duration_ms);
  stopDTMF();
}

void stopDTMF()
{
  uint16_t reg = 0;
  reg |= (0b0000 << 12); // TX mode = disabled
  cbusWrite16(0xE1, reg);
}

uint8_t dtmfSymbolFromChar(char c)
{
  switch (c)
  {
    case 'D':
    case 'd':
      return 0x0;
    case '1':
      return 0x1;
    case '2':
      return 0x2;
    case '3':
      return 0x3;
    case '4':
      return 0x4;
    case '5':
      return 0x5;
    case '6':
      return 0x6;
    case '7':
      return 0x7;
    case '8':
      return 0x8;
    case '9':
      return 0x9;
    case '0':
      return 0xA;
    case '*':
      return 0xB;
    case '#':
      return 0xC;
    case 'A':
    case 'a':
      return 0xD;
    case 'B':
    case 'b':
      return 0xE;
    case 'C':
    case 'c':
      return 0xF;
    default:
      return 0xFF; // invalid
  }
}

void cbusReset()
{
  digitalWrite(CMX_CS_PIN, LOW);
  SPI.transfer(0x01); // General reset command
  digitalWrite(CMX_CS_PIN, HIGH);
}

void cbusWrite8(uint8_t addr, uint8_t data)
{
  digitalWrite(CMX_CS_PIN, LOW);
  SPI.transfer(addr);
  SPI.transfer(data);
  digitalWrite(CMX_CS_PIN, HIGH);
}

void cbusWrite16(uint8_t addr, uint16_t data)
{
  digitalWrite(CMX_CS_PIN, LOW);
  SPI.transfer(addr);
  SPI.transfer((data >> 8) & 0xFF); // MSB first
  SPI.transfer(data & 0xFF);        // LSB
  digitalWrite(CMX_CS_PIN, HIGH);
}

uint8_t cbusRead8(uint8_t addr)
{
  digitalWrite(CMX_CS_PIN, LOW);
  SPI.transfer(addr);
  uint8_t value = SPI.transfer(0x00);
  digitalWrite(CMX_CS_PIN, HIGH);
  return value;
}

uint16_t cbusRead16(uint8_t addr)
{
  digitalWrite(CMX_CS_PIN, LOW);
  SPI.transfer(addr);
  uint16_t msb = SPI.transfer(0x00);
  uint16_t lsb = SPI.transfer(0x00);
  digitalWrite(CMX_CS_PIN, HIGH);
  return (msb << 8) | lsb;
}

void loop() {
  if (Serial.available() > 0) {
    String command = Serial.readStringUntil('\n');  // Read until newline
    command.trim();  // Remove whitespace

    Serial.println("received " + command);
    if (command == "off") {
      offHook();
    } else if (command == "on") {
      onHook();
    } else if (command == "status") {
      uint16_t status = readStatus();
      Serial.print("Status Register: 0x");
      Serial.println(status, HEX);
    } else {
      Serial.println("playing");
      playDTMF(command[0], 500);
    
    }
    
    
  }
}
