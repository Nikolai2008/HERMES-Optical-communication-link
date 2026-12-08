/*
 * HERMES — Optical Communication Prototype
 * Copyright (c) 2026 theONcompany (Oliver Batista Hansen, Nikolai Emil Tataru Kjaer & Felix Jörg Streichhahn GbR)
 * All rights reserved.
 *
 * Author: Nikolai Emil Tataru Kjaer
 * Project: https://github.com/Nikolai2008/HERMES-Optical-communication-link

 */



 

# HERMES - Optical Communication Prototype

HERMES is an ESP32 based optical communication prototype that send short text messages between two boards.

- **Board A** receives text from a computer trough USB serial and transmits it optically.
- **Board B** receives the message from Board A and sends an optical acknowldgement.
- Board A reports sucessful delivery when it receives the matching acknowldgement.

The current sketch and serial messages use ther earlier name **Ares**. This is expected.

## Hardware requirements

The prototype uses two ESP32-C3 boards, each with an infrared
transmitter and receiver. The schematic identifies the board
as ESP32-C3-DevKitM-1.

### Components per node

Reference: Component / value 

U1: ESP32-C3-DevKitM-1 
D1: TSAL6200 infrared LED 
U2: TSDP34338 infrared receiver 
Q1: BC337 NPN transistor 
R1: 47 Ω, 1 W 
R2: 330 Ω 
R3: 10 kΩ 
R4: 100 Ω 
C1: 100 µF capacitor, polarized 
C2: 100 nF capacitor
C3: 10 µF capacitor 
C4: 100 nF capacitor

Two complete nodes are required for text transmission and
optical acknowledgement.

### Firmware pin assignments

ESP32-C3 GPIO: Function
GPIO3:         Optical transmitter control
GPIO4:         Optical receiver input

These are GPIO numbers, not physical header pin positions.

Follow the project schematic for circuit connections and
component polarity. The component list documents the schematic;
it does not establish that the assembled circuit has been tested.

### Firmware configuration

- Target ESP32 core version stated in the sketch: 3.3.12.
- Serial Monitor: 115200 baud.
- Line ending: Newline or Both NL & CR.
- Board A: `#define ARES_NODE_A 1`.
- Board B: `#define ARES_NODE_A 0`.
- Optical carrier configured in firmware: 38.4 kHz.

## Software requirements

- Ardunio IDE.
- ESP32 board support package.
- `ARES_Optical.ino`.
- `decoder.h`.

The sketch identefies **Arduino ESP32 core 3.3.12** as its target version. Its RMT carries configuration includes a version specific implementation comment, so other versions should be checked before use.

No additional third party Arduino libraries are referenced by the supllied code.

## Prepare the project

Place the files in this folder structur:

```text
ARES_Optical/
ARES_Optical.ino
decoder.h
```

Keep `decoder.h` in the same folder as the sketch.

The header must contain C++ source code. If copying from formatted text, REMOVE formatting artifacts such as `\#`

## Program Board A

1. Open `ARES_Optical.ino` in Arduino IDE.
2. Connect Board A to your computer.
3. Select the correct board and serial port.
4. Set the role definition near the top of the sketch to:

  ```cpp
  #ifndef ARES_NODE_A
  #define ARES_NODE_A 1
  #endif
  ```
5. Compile and upload the sketch.

Board A is the board used to send messages from your computer.

## Program Board B

1. Connect your second board.
2. Select its serial port.
3. Change the role definition to:

   ```cpp
   #ifndef ARES_NODE_A
   #define ARES_NODE_A 0
   #endif
   ```

4. Compile and upload the sketch.

Board B receives messages and acknowledges them automatically.

## Start the System

1. Power both boards.
2. Position the optical hardware so A´s transmitter can reach B´s receiver and B´s transmitter can reach A´s receiver.
3. Connect Board A to your computer and open its serial monitor on 115200 baud rate.
4. Set the line ending to **Newline** or **Both NL & CR**.

Commands are processed when a new line is received. Selecting "No line ending" or "carriage return" only will submit a command.

At startup Board A prints:

```text
ARES OPTICAL / NODE A / TX=3 RX=4 /38400Hz
```

Board B print the equivalent message with `NODE B`.

If needed, reset the board with Serial Monitor open to see its startup message.

## Send a message

In Board A´s Serial Monitor enter a message such as:

```text
Hello HERMES
```

Press Enter or click Send.

Messages must contain **1-24 printable ASCII characters**, including spaces. Letters, numbers and ordinary punctuation are supported. Emoji, accented letters, and other non-ASCII characters are not supported.

##Serial commands

Commands are casesensitive and must be submitted with a new line.

|            Input            |                    Action                     |
|-----------------------------|-----------------------------------------------|
|   Any valid text message    |          Send from Board A to Board B         |
|         `/auto`             | Toggle automatic test transmission on Board A |
|        `/stats`             |    Print counters for the connected board     |

### Automatic test

Send:
```text
/auto
```

Board A prints:

```text
AUTO ON
```

It begins sending:

```text
ARES optical test
```

The test repeats approximately every three seconds when no message is awaiting acknowledgement.

Send `/auto` again to stop.

```text
AUTO OFF
```

Use this command on Board A. Board B does NOT initiate test transmission, even though its command parser can print `AUTO ON`.

### Statistics

Send:

```text
/stats
```

Example:

```text
received=0 deliverd=5 failes=1 bad=0
```

Each board keeps its own counters:

|  Counter     |  Meaning                                                                                  |
|--------------|-------------------------------------------------------------------------------------------|
|  `received`  |  Valid, non duplicate data messages accepted by Board B                                   |
|  `delivered` |  Messages acknowledged successfully on Board A                                            |
|  `failed`    |  Messages for which Board A exhausted all attemps without a matching acknowledgements     |
|  `bad`       |  Completed frames rejection by CRC/format checks plus receiver edge buffer overflow events|

The `bad` counter does NOT count every rejected optical pulseor incomplete fram.

Counters are stored in memory and reset when the board restarts.

## Retries and acknowledgements

After transmitting, Board A waits **700 ms** for an acknowledgement.

If none arrives, it retries the same message up to **three transmission attampts totwl**.

After the final timeout it reports:

```text
FAILED seq=1 (no optical ACK)
```

This means delivery was not comfirmed. Board B may still have recieved the message if the return acknowledgement was lost.

Board B recognizes a repeated sequence number matching its last accepted message. It acknowledges that message again withouth counting it as a new reception:

```text
RX duplicate seq=1; ACK again
```

## Current limitations

- User text travels from Board a to Board B only.
- Board B´s return transmission is an acknowledgemtn, not a text reply.
- Messages are limited to 24 printable ASCII characters.
- Only one outgoing message can be pending.
- No persistent message storage is implemented.
- CRC detects transmission errors; encrypting and authentication are not implemented.
- Duplicate detection remebers only the most recently accepted sequence number and is cleared by a restart.
- Board A´s sequense counter restarts after reboot. If only A restarts, a sequence number may match B´s last recieved message and be treated as a duplicate.
- Operating range and reliability mus be measured wth the actual hardware.

## Protocol overview

Each frame contains:

|  Field                                         |  Size        |
|------------------------------------------------|--------------|
|  Start marker (`0xA7`)                         |  1 byte      |
|  Type data (`1`) or acknowledgement (`2`)      |  1 byte      |
|  Sequence number, most significant byte first  |  2bytes      |
|  Payload length                                |  1 byte      |
|  Payload                                       |  0-24 bytes  |     
|  CRC-16, most significant byte first           |  2 bytes     |

The CRC uses polynomila `0x1021`, initial value `0xFFFF`, no reflection and no final XOR.

Data is transmitted most significant bit first using optical bursts and variable gaps. Receivers are muted during local transmission to suppre selfreception.

## Validation status

These instructions describe the supplied source code. Compilation, wiring, operating rand and physical communication have not been independetly verified as part of this documentation.



Made by humany on earth. (6)
