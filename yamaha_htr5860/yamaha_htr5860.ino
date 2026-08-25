#include <Arduino.h>

// Yamaha HTR-5860 infrared control for Teensy++ 2.0.
// Connect an external IR LED through a 180-220 ohm resistor to IR_LED_PIN.
constexpr uint8_t IR_LED_PIN = LED_BUILTIN;
constexpr char FIRMWARE_VERSION[] = "1.1.0";

// One full NEC frame followed by these repeat frames lasts about 5 seconds.
constexpr uint8_t APPLE_TV_LEARN_REPEATS = 45;

// Software-generated carrier: approximately 38 kHz, 1/3 duty cycle.
constexpr uint16_t IR_PERIOD_US = 26;
constexpr uint16_t IR_HIGH_US   = 9;
constexpr uint16_t IR_LOW_US    = 17;

// NEC frames in on-wire, MSB-first order. Power codes 7A-1D and 7A-1E were
// confirmed on an HTR-5860 configured for Remote ID1.
constexpr uint32_t YAMAHA_POWER_ON   = 0x5EA1B847UL;
constexpr uint32_t YAMAHA_STANDBY    = 0x5EA17887UL;
constexpr uint32_t YAMAHA_VOLUME_UP   = 0x5EA158A7UL;
constexpr uint32_t YAMAHA_VOLUME_DOWN = 0x5EA1D827UL;
constexpr uint32_t YAMAHA_MUTE        = 0x5EA138C7UL;

constexpr uint32_t YAMAHA_INPUT_CD       = 0x5EA1A857UL;
constexpr uint32_t YAMAHA_INPUT_TUNER    = 0x5EA16897UL;
constexpr uint32_t YAMAHA_INPUT_DVD      = 0x5EA1837CUL;
constexpr uint32_t YAMAHA_INPUT_DTV_CBL  = 0x5EA12AD5UL;
constexpr uint32_t YAMAHA_INPUT_V_AUX    = 0x5EA1AA55UL;
constexpr uint32_t YAMAHA_INPUT_MD_CDR   = 0x5EA1936CUL;
constexpr uint32_t YAMAHA_INPUT_DVR_VCR2 = 0x5EA1C837UL;
constexpr uint32_t YAMAHA_INPUT_MULTI_CH = 0x5EA1E11EUL;

// HTR-5890 remote RAV350 menu codes: 7A-9C, 7A-98, 7A-99, 7A-53,
// 7A-52, 7A-DE and 7A-AA. These provide access to DIMMER in OPTION MENU.
constexpr uint32_t YAMAHA_SET_MENU    = 0x5EA139C6UL;
constexpr uint32_t YAMAHA_MENU_UP     = 0x5EA119E6UL;
constexpr uint32_t YAMAHA_MENU_DOWN   = 0x5EA19966UL;
constexpr uint32_t YAMAHA_MENU_LEFT   = 0x5EA1CA35UL;
constexpr uint32_t YAMAHA_MENU_RIGHT  = 0x5EA14AB5UL;
constexpr uint32_t YAMAHA_MENU_ENTER  = 0x5EA17B84UL;
constexpr uint32_t YAMAHA_MENU_RETURN = 0x5EA155AAUL;

// Optionally select an input once before the first volume or mute command.
// Change the frame and name together to choose a different input.
constexpr bool SELECT_INPUT_BEFORE_FIRST_VOLUME = true;
constexpr uint32_t FIRST_VOLUME_INPUT_FRAME = YAMAHA_INPUT_DTV_CBL;
constexpr char FIRST_VOLUME_INPUT_NAME[] = "DTV/CBL";
constexpr uint16_t INPUT_SETTLE_DELAY_MS = 100;

bool volumeInputPrepared = false;

void writeIrMark(uint16_t durationUs)
{
    while (durationUs >= IR_PERIOD_US) {
        digitalWriteFast(IR_LED_PIN, HIGH);
        delayMicroseconds(IR_HIGH_US);
        digitalWriteFast(IR_LED_PIN, LOW);
        delayMicroseconds(IR_LOW_US);
        durationUs -= IR_PERIOD_US;
    }
}

void writeIrSpace(uint32_t durationUs)
{
    digitalWriteFast(IR_LED_PIN, LOW);
    while (durationUs > 16000) {
        delayMicroseconds(16000);
        durationUs -= 16000;
    }
    delayMicroseconds(static_cast<uint16_t>(durationUs));
}

void sendNecFrame(uint32_t frame)
{
    writeIrMark(9000);
    writeIrSpace(4500);

    for (int8_t bit = 31; bit >= 0; --bit) {
        writeIrMark(560);
        writeIrSpace((frame & (1UL << bit)) ? 1690 : 560);
    }

    writeIrMark(560);
    writeIrSpace(40000);
}

void sendNecRepeatFrame()
{
    // Standard NEC hold frame. Keep repeat-frame starts about 110 ms apart.
    writeIrMark(9000);
    writeIrSpace(2250);
    writeIrMark(560);
    writeIrSpace(98190);
}

void sendCommand(const char *name, uint32_t frame)
{
    // Send IR before writing to USB Serial so logging cannot disturb timing.
    sendNecFrame(frame);

    if (Serial) {
        Serial.print(name);
        Serial.print(": 0x");
        Serial.println(frame, HEX);
    }
}

void sendVolumeCommand(const char *name, uint32_t frame)
{
    const bool selectInput =
        SELECT_INPUT_BEFORE_FIRST_VOLUME && !volumeInputPrepared;

    if (selectInput) {
        sendNecFrame(FIRST_VOLUME_INPUT_FRAME);
        delay(INPUT_SETTLE_DELAY_MS);
        volumeInputPrepared = true;
    }

    sendNecFrame(frame);

    if (Serial) {
        if (selectInput) {
            Serial.print("Input ");
            Serial.print(FIRST_VOLUME_INPUT_NAME);
            Serial.print(": 0x");
            Serial.println(FIRST_VOLUME_INPUT_FRAME, HEX);
        }

        Serial.print(name);
        Serial.print(": 0x");
        Serial.println(frame, HEX);
    }
}

void sendInputCommand(const char *name, uint32_t frame)
{
    sendCommand(name, frame);
    volumeInputPrepared = true;
}

void sendAppleTvLearningCommand(const char *name, uint32_t frame)
{
    // Match a physical NEC remote: one complete command, then short repeat
    // frames for as long as the button remains pressed.
    sendNecFrame(frame);
    for (uint8_t repeat = 0; repeat < APPLE_TV_LEARN_REPEATS; ++repeat) {
        sendNecRepeatFrame();
    }

    if (Serial) {
        Serial.print("Apple TV learn ");
        Serial.print(name);
        Serial.print(": 0x");
        Serial.print(frame, HEX);
        Serial.println(" (5 s NEC hold)");
    }
}

void printHelp()
{
    if (!Serial) {
        return;
    }

    Serial.print("Yamaha HTR-5860 IR remote v");
    Serial.println(FIRMWARE_VERSION);
    Serial.println("Commands:");
    Serial.println("  1 / 0  power on / standby");
    Serial.println("  = / -  volume up / down");
    Serial.println("  m      mute");
    Serial.println("  U / D / M  hold volume up/down/mute for Apple TV");
    Serial.println("  c/t/d/a/v/e/r/x  select input");
    Serial.println("  9      SET MENU");
    Serial.println("  8/2/4/6  menu up/down/left/right");
    Serial.println("  5/7    menu enter/return");
    Serial.println("  h      show this help");

    if (SELECT_INPUT_BEFORE_FIRST_VOLUME) {
        Serial.print("First volume command selects input: ");
        Serial.println(FIRST_VOLUME_INPUT_NAME);
    }
}

void handleSerialCommand(char command)
{
    switch (command) {
        case '1':
            volumeInputPrepared = false;
            sendCommand("Power ON", YAMAHA_POWER_ON);
            break;

        case '0':
            volumeInputPrepared = false;
            sendCommand("Standby", YAMAHA_STANDBY);
            break;

        case '=':
            sendVolumeCommand("Volume up", YAMAHA_VOLUME_UP);
            break;

        case '-':
            sendVolumeCommand("Volume down", YAMAHA_VOLUME_DOWN);
            break;

        case 'm':
            sendVolumeCommand("Mute", YAMAHA_MUTE);
            break;

        case 'U':
            sendAppleTvLearningCommand("Volume up", YAMAHA_VOLUME_UP);
            break;

        case 'D':
            sendAppleTvLearningCommand("Volume down", YAMAHA_VOLUME_DOWN);
            break;

        case 'M':
            sendAppleTvLearningCommand("Mute", YAMAHA_MUTE);
            break;

        case 'c':
            sendInputCommand("Input CD", YAMAHA_INPUT_CD);
            break;

        case 't':
            sendInputCommand("Input TUNER", YAMAHA_INPUT_TUNER);
            break;

        case 'd':
            sendInputCommand("Input DVD", YAMAHA_INPUT_DVD);
            break;

        case 'a':
            sendInputCommand("Input DTV/CBL", YAMAHA_INPUT_DTV_CBL);
            break;

        case 'v':
            sendInputCommand("Input V-AUX", YAMAHA_INPUT_V_AUX);
            break;

        case 'e':
            sendInputCommand("Input MD/CD-R", YAMAHA_INPUT_MD_CDR);
            break;

        case 'r':
            sendInputCommand("Input DVR/VCR2", YAMAHA_INPUT_DVR_VCR2);
            break;

        case 'x':
            sendInputCommand("Input MULTI CH", YAMAHA_INPUT_MULTI_CH);
            break;

        case '9':
            sendCommand("SET MENU", YAMAHA_SET_MENU);
            break;

        case '8':
            sendCommand("Menu up", YAMAHA_MENU_UP);
            break;

        case '2':
            sendCommand("Menu down", YAMAHA_MENU_DOWN);
            break;

        case '4':
            sendCommand("Menu left", YAMAHA_MENU_LEFT);
            break;

        case '6':
            sendCommand("Menu right", YAMAHA_MENU_RIGHT);
            break;

        case '5':
            sendCommand("Menu enter", YAMAHA_MENU_ENTER);
            break;

        case '7':
            sendCommand("Menu return", YAMAHA_MENU_RETURN);
            break;

        case 'h':
            printHelp();
            break;
    }
}

void setup()
{
    pinMode(IR_LED_PIN, OUTPUT);
    digitalWriteFast(IR_LED_PIN, LOW);

    Serial.begin(115200);
    printHelp();
}

void loop()
{
    if (Serial.available()) {
        handleSerialCommand(Serial.read());
    }
}
