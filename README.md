# C Solana Vanity Address Generator

## 1. Install dependenices

### Ubuntu/Debian

```bash
sudo apt-get update
sudo apt-get install -y build-essential libsodium-dev libsqlite3-dev
```

### MacOS

```bash
brew install libsodium sqlite3
export LDFLAGS="-L/opt/homebrew/opt/sqlite/lib"
```

## 2. Compile the program

### Ubuntu/Debian

```bash
gcc -O3 -march=native -o vanity_generator vanity_generator.c -lsodium -lsqlite3 -lpthread -lm
```

### macOS Silicon (Apple M1/M2/M3)

```bash
gcc -O3 -march=native -o vanity_generator vanity_generator.c \
  -I/opt/homebrew/include \
  -L/opt/homebrew/lib \
  -lsodium -lsqlite3 -lpthread -lm
```

### macOS Intel (x86_64)

```bash
gcc -O3 -march=native -o vanity_generator vanity_generator.c \
  -I/usr/local/include \
  -L/usr/local/lib \
  -lsodium -lsqlite3 -lpthread -lm
```

## 3. Run the generator

```bash
./vanity_generator
```

The program will create a vanity_keys.db SQLite database file in the current directory.

## Notes

Default threads: 8


