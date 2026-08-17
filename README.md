# Error Detection

A working Sender/Receiver simulation over TCP sockets, plus an offline
benchmark tool that generates the comparison tables/graphs the report asks for.

## Build

```bash
make          # Compiles sender, receiver, benchmark, and adversarial tools
make clean    # Removes build/ and out/ directories
```

## 1. Run the live sender/receiver demo

Receiver side:

```bash
./build/receiver --output received_data.bin --port 9000
```

### If on different computer: find receiver ip address

```bash
# Unix
ip addr show    # or: ifconfig
# Windows
ipconfig
```

Sender side:

````bash
./build/sender --input input.txt --scheme crc32 --error burst --param 8 --prob 0.5 --ip 127.0.0.1 --port 9000

# scheme:     checksum | crc8 | crc10 | crc16 | crc32
# error_type: none | single | two | odd | burst
# param:      odd -> number of bit errors (must be odd, default 3)
#             burst -> burst length in bits (default 5)
# error_prob: probability a given frame is corrupted, default 0.5


```bash
# sender side
ping <receiver ip> ## for connectivity
./build/sender input.txt crc16 single 0 0.5 <receiver ip> 5050
````

# examples

```bash
./build/sender input.txt crc16 none
./build/sender input.txt checksum single
./build/sender input.txt crc32 burst 8
./build/sender input.txt crc10 odd 5
```

## 2. Generate report data

```bash
make bench
# or manually:
./build/benchmark --trials 500 --payload 518 --seed 42 --outdir out
```

Produces:

- `results.csv` — detection rate and average encode/check time (ns) for
  every scheme × error-type combination. Straight to a bar chart / table.
- `checksum_vs_crc32.csv` : for comparison between checksum and crc32
