#include <Arduino.h>
#define SUPPRESS_ERROR_MESSAGE_FOR_BEGIN
#include <IRremote.hpp>

// JVC RX-950V infrared-control starter for Teensy++ 2.0.
// Connect a 940 nm IR LED through a 180-220 ohm resistor.
constexpr uint8_t IR_LED_PIN = LED_BUILTIN;
constexpr char FIRMWARE_VERSION[] = "1.1.0";

constexpr uint8_t JVC_NORMAL_REPEATS = 1; // Initial word + one repeat.
constexpr uint8_t APPLE_TV_LEARN_FRAMES = 85; // Approximately 5 seconds.
constexpr uint8_t APPLE_TV_FRAME_GAP_MS = 20;

// Published JVC receiver codes. Test them on the RX-950V before adding more
// commands: an open command table for the original RM-SR950 remote was not
// found. JVC frames are sent address first, MSB first.
constexpr uint8_t JVC_RECEIVER_ADDRESS = 0xC5;
constexpr uint8_t JVC_POWER_ON = 0xB8;
constexpr uint8_t JVC_POWER_OFF = 0x58;
constexpr uint8_t JVC_POWER_TOGGLE = 0xE8;
constexpr uint8_t JVC_VOLUME_UP = 0x78;
constexpr uint8_t JVC_VOLUME_DOWN = 0xF8;
constexpr uint8_t JVC_MUTE = 0x38;

constexpr uint8_t JVC_INPUT_CD = 0xBC;
constexpr uint8_t JVC_INPUT_FM_AM = 0xD0;
constexpr uint8_t JVC_INPUT_DVD = 0xC2;
constexpr uint8_t JVC_INPUT_TV_DBS = 0x08;
constexpr uint8_t JVC_INPUT_VIDEO = 0x48;
constexpr uint8_t JVC_INPUT_TAPE = 0xFC;
constexpr uint8_t JVC_INPUT_VCR2 = 0xE2;
constexpr uint8_t JVC_INPUT_PHONO = 0x3C;

// Menu/navigation codes use a second JVC address. They are taken from the
// RM-SR884U command set and are experimental on the older RX-950V/RM-SR950.
constexpr uint8_t JVC_MENU_ADDRESS = 0xF5;
constexpr uint8_t JVC_MENU_SET = 0x9E;
constexpr uint8_t JVC_MENU_UP = 0x0E;
constexpr uint8_t JVC_MENU_DOWN = 0x8E;
constexpr uint8_t JVC_MENU_LEFT = 0xCE;
constexpr uint8_t JVC_MENU_RIGHT = 0x4E;
constexpr uint8_t JVC_MENU_EXIT = 0x1E;

uint8_t reverseBits(uint8_t value)
{
    value = (value >> 4) | (value << 4);
    value = ((value & 0xCC) >> 2) | ((value & 0x33) << 2);
    return ((value & 0xAA) >> 1) | ((value & 0x55) << 1);
}

void sendJvcCommand(uint8_t address, uint8_t command, uint8_t repeats)
{
    // The published codes are written in on-wire MSB-first form. IRremote's
    // modern JVC API accepts semantic bytes and transmits them LSB first.
    IrSender.sendJVC(reverseBits(address), reverseBits(command), repeats);
}

void printHexByte(uint8_t value)
{
    if (value < 0x10) {
        Serial.print('0');
    }
    Serial.print(value, HEX);
}

void sendCommand(const char *name, uint8_t address, uint8_t command)
{
    // Send IR before USB logging so Serial cannot disturb signal timing.
    sendJvcCommand(address, command, JVC_NORMAL_REPEATS);

    if (Serial) {
        Serial.print(name);
        Serial.print(": 0x");
        printHexByte(address);
        printHexByte(command);
        Serial.println();
    }
}

void sendAppleTvLearningCommand(const char *name, uint8_t command)
{
    // Apple TV can reject JVC's native headerless hold repeats. Present it with
    // a stream of identical, independently decodable frames instead: every
    // frame has a header and there are no headerless repeat words.
    for (uint8_t frame = 0; frame < APPLE_TV_LEARN_FRAMES; ++frame) {
        sendJvcCommand(JVC_RECEIVER_ADDRESS, command, 0);
        delay(APPLE_TV_FRAME_GAP_MS);
    }

    if (Serial) {
        Serial.print("Apple TV learn ");
        Serial.print(name);
        Serial.print(": 0x");
        printHexByte(JVC_RECEIVER_ADDRESS);
        printHexByte(command);
        Serial.println(" (5 s)");
    }
}

void printHelp()
{
    if (!Serial) {
        return;
    }

    Serial.print("JVC RX-950V IR remote v");
    Serial.println(FIRMWARE_VERSION);
    Serial.println("Commands:");
    Serial.println("  1  power on");
    Serial.println("  0  power off");
    Serial.println("  p  power toggle");
    Serial.println("  = / -  volume up / down");
    Serial.println("  m  mute");
    Serial.println("  U / D / M  hold volume up/down/mute for Apple TV");
    Serial.println("  c/t/d/a/v/e/r/x  select input");
    Serial.println("  9  settings/set (experimental)");
    Serial.println("  8/2/4/6  up/down/left/right (experimental)");
    Serial.println("  5/7  set/exit (experimental)");
    Serial.println("  h  show this help");
}

void handleSerialCommand(char command)
{
    switch (command) {
        case '1':
            sendCommand("Power ON", JVC_RECEIVER_ADDRESS, JVC_POWER_ON);
            break;

        case '0':
            sendCommand("Power OFF", JVC_RECEIVER_ADDRESS, JVC_POWER_OFF);
            break;

        case 'p':
            sendCommand(
                "Power toggle", JVC_RECEIVER_ADDRESS, JVC_POWER_TOGGLE);
            break;

        case '=':
            sendCommand("Volume up", JVC_RECEIVER_ADDRESS, JVC_VOLUME_UP);
            break;

        case '-':
            sendCommand("Volume down", JVC_RECEIVER_ADDRESS, JVC_VOLUME_DOWN);
            break;

        case 'm':
            sendCommand("Mute", JVC_RECEIVER_ADDRESS, JVC_MUTE);
            break;

        case 'U':
            sendAppleTvLearningCommand("Volume up", JVC_VOLUME_UP);
            break;

        case 'D':
            sendAppleTvLearningCommand("Volume down", JVC_VOLUME_DOWN);
            break;

        case 'M':
            sendAppleTvLearningCommand("Mute", JVC_MUTE);
            break;

        case 'c':
            sendCommand("Input CD", JVC_RECEIVER_ADDRESS, JVC_INPUT_CD);
            break;

        case 't':
            sendCommand(
                "Input FM/AM", JVC_RECEIVER_ADDRESS, JVC_INPUT_FM_AM);
            break;

        case 'd':
            sendCommand("Input DVD", JVC_RECEIVER_ADDRESS, JVC_INPUT_DVD);
            break;

        case 'a':
            sendCommand(
                "Input TV/DBS", JVC_RECEIVER_ADDRESS, JVC_INPUT_TV_DBS);
            break;

        case 'v':
            sendCommand("Input Video", JVC_RECEIVER_ADDRESS, JVC_INPUT_VIDEO);
            break;

        case 'e':
            sendCommand("Input Tape", JVC_RECEIVER_ADDRESS, JVC_INPUT_TAPE);
            break;

        case 'r':
            sendCommand("Input VCR2", JVC_RECEIVER_ADDRESS, JVC_INPUT_VCR2);
            break;

        case 'x':
            sendCommand("Input Phono", JVC_RECEIVER_ADDRESS, JVC_INPUT_PHONO);
            break;

        case '9':
        case '5':
            sendCommand("Settings/Set", JVC_MENU_ADDRESS, JVC_MENU_SET);
            break;

        case '8':
            sendCommand("Up", JVC_MENU_ADDRESS, JVC_MENU_UP);
            break;

        case '2':
            sendCommand("Down", JVC_MENU_ADDRESS, JVC_MENU_DOWN);
            break;

        case '4':
            sendCommand("Left", JVC_MENU_ADDRESS, JVC_MENU_LEFT);
            break;

        case '6':
            sendCommand("Right", JVC_MENU_ADDRESS, JVC_MENU_RIGHT);
            break;

        case '7':
            sendCommand("Exit", JVC_MENU_ADDRESS, JVC_MENU_EXIT);
            break;

        case 'h':
            printHelp();
            break;
    }
}

void setup()
{
    IrSender.begin(IR_LED_PIN, false, 0);

    Serial.begin(115200);
    printHelp();
}

void loop()
{
    if (Serial.available()) {
        handleSerialCommand(Serial.read());
    }
}
