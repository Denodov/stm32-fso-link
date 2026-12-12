# Secure FSO Link

**An encrypted, bidirectional free-space optical communication link using STM32 microcontrollers and Raspberry Pi.**

### Hardware

| Component | Role |
| --- | --- |
| 2 × STM32F303K8 Nucleo-32 boards | Physical layer, framing, encryption, and link FSM |
| Raspberry Pi computer | UART message interface and data logging |
| Laser driver modules | Optical transmission |
| Photodiodes, amplifiers, and comparators | Optical reception and bit recovery |
| Lenses and optical filters | Signal collection and ambient-light rejection |
| Servos | Automatic alignment |

## Chat and link statistics

Flash the current firmware to both boards. On each computer, install Python's
`pyserial` package, close picocom (only one program can use the serial port),
and run the chat terminal from the repository root:

```sh
python3 host/chat_terminal.py /dev/ttyACM0 --stats-file link-stats.log
```

Use the appropriate serial port on each computer. In a second terminal on
each computer, follow the statistics separately:

```sh
tail -n 0 -F link-stats.log
```

Type a message and press Enter in the chat terminal. `You:` confirms that the
message was sent to the local STM32; it is not confirmation of remote delivery.
`Them:` marks received chat. Link status is shown in the chat window, and
statistics are appended to the log file. 
