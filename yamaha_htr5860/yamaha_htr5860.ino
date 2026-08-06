/*
  Blink

  Turns an LED on for one second, then off for one second, repeatedly.

  Most Arduinos have an on-board LED you can control. On the UNO, MEGA and ZERO
  it is attached to digital pin 13, on MKR1000 on pin 6. LED_BUILTIN is set to
  the correct LED pin independent of which board is used.
  If you want to know what pin the on-board LED is connected to on your Arduino
  model, check the Technical Specs of your board at:
  https://docs.arduino.cc/hardware/

  modified 8 May 2014
  by Scott Fitzgerald
  modified 2 Sep 2016
  by Arturo Guadalupi
  modified 8 Sep 2016
  by Colby Newman

  This example code is in the public domain.

  https://docs.arduino.cc/built-in-examples/basics/Blink/
*/
constexpr uint8_t IR_LED_PIN = LED_BUILTIN;

// Confirmed working on Yamaha HTR-5860 (Remote ID1).
constexpr uint32_t YAMAHA_POWER_ON = 0x5EA1B847UL; // Yamaha 7A-1D
constexpr uint32_t YAMAHA_STANDBY  = 0x5EA17887UL; // Yamaha 7A-1E
constexpr uint32_t YAMAHA_VOLUME_UP  = 0x5EA158A7UL;
constexpr uint32_t YAMAHA_VOLUME_DOWN = 0x5EA1D827UL;
constexpr uint32_t YAMAHA_MUTE       = 0x5EA138C7UL;

constexpr uint32_t YAMAHA_INPUT_CD       = 0x5EA1A857UL;
constexpr uint32_t YAMAHA_INPUT_TUNER    = 0x5EA16897UL;
constexpr uint32_t YAMAHA_INPUT_DVD      = 0x5EA1837CUL;
constexpr uint32_t YAMAHA_INPUT_DTV_CBL  = 0x5EA12AD5UL;
constexpr uint32_t YAMAHA_INPUT_V_AUX    = 0x5EA1AA55UL;
constexpr uint32_t YAMAHA_INPUT_MD_CDR   = 0x5EA1936CUL;
constexpr uint32_t YAMAHA_INPUT_DVR_VCR2 = 0x5EA1C837UL;
constexpr uint32_t YAMAHA_INPUT_MULTI_CH = 0x5EA1E11EUL;

void writeIrMark(uint16_t durationUs)
{
    while (durationUs >= 26) {
        digitalWriteFast(IR_LED_PIN, HIGH);
        delayMicroseconds(9);
        digitalWriteFast(IR_LED_PIN, LOW);
        delayMicroseconds(17);
        durationUs -= 26;
    }
}

void writeIrSpace(uint16_t durationUs)
{
    digitalWriteFast(IR_LED_PIN, LOW);
    delayMicroseconds(durationUs);
}

void sendNecRaw(uint32_t frame)
{
    // NEC leader.
    writeIrMark(9000);
    writeIrSpace(4500);

    // The constants above are already arranged in transmission order.
    for (int8_t bit = 31; bit >= 0; --bit) {
        writeIrMark(560);
        writeIrSpace((frame & (1UL << bit)) ? 1690 : 560);
    }

    // Stop mark and enough idle time before another command.
    writeIrMark(560);
    writeIrSpace(40000);
}

void sendCommand(const char *name, uint32_t frame)
{
    sendNecRaw(frame);

    if (Serial) {
        Serial.print(name);
        Serial.print(": 0x");
        Serial.println(frame, HEX);
    }
}

void printHelp()
{
    if (!Serial) {
        return;
    }

    Serial.println("Yamaha HTR-5860 experimental IR commands:");
    Serial.println("  1 / 0  power on / standby (single 7A frame)");
    Serial.println("  + / -  volume up / down");
    Serial.println("  m      mute");
    Serial.println("  c/t/d/a/v/e/r/x  select input");
    Serial.println("  h      show this help");
}

// the setup function runs once when you press reset or power the board
void setup() {
  // initialize digital pin LED_BUILTIN as an output.
  pinMode(LED_BUILTIN, OUTPUT);

  Serial.begin(115200);

  pinMode(IR_LED_PIN, OUTPUT);
  digitalWrite(IR_LED_PIN, LOW);

  printHelp();
}

// the loop function runs over and over again forever
void loop() {
    if (!Serial.available()) {
        return;
    }

    switch (Serial.read()) {

        case '1':
            sendCommand("Power ON", YAMAHA_POWER_ON);
            break;

        case '0':
            sendCommand("Standby", YAMAHA_STANDBY);
            break;

        case '+':
            sendCommand("Volume up", YAMAHA_VOLUME_UP);
            break;

        case '-':
            sendCommand("Volume down", YAMAHA_VOLUME_DOWN);
            break;

        case 'm':
            sendCommand("Mute", YAMAHA_MUTE);
            break;

        case 'c': sendCommand("Input CD", YAMAHA_INPUT_CD); break;
        case 't': sendCommand("Input TUNER", YAMAHA_INPUT_TUNER); break;
        case 'd': sendCommand("Input DVD", YAMAHA_INPUT_DVD); break;
        case 'a': sendCommand("Input DTV/CBL", YAMAHA_INPUT_DTV_CBL); break;
        case 'v': sendCommand("Input V-AUX", YAMAHA_INPUT_V_AUX); break;
        case 'e': sendCommand("Input MD/CD-R", YAMAHA_INPUT_MD_CDR); break;
        case 'r': sendCommand("Input DVR/VCR2", YAMAHA_INPUT_DVR_VCR2); break;
        case 'x': sendCommand("Input MULTI CH", YAMAHA_INPUT_MULTI_CH); break;

        case 'h':
            printHelp();
            break;
    }
}
