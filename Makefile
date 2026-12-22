CC = cl65
CFLAGS = -Oirs -t nes -C bonifexd.cfg
SOURCES = crt0.s main.c DanseMacabre.c vs_mode.c
TARGET = bonifexd.nes

all: $(TARGET)

$(TARGET): $(SOURCES) tiles.chr bonifexd.cfg
	$(CC) $(CFLAGS) -o $(TARGET) $(SOURCES)

clean:
	rm -f *.o $(TARGET)
