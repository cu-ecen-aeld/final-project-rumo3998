TARGET = sensor_testv2
SRC = sensor_testv2.c mcp23017_buttons.c sht3x.c gps6mv2.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -Wall -Wextra -O2 $(SRC) -o $(TARGET) $(LDFLAGS) 

clean:
	rm -f $(TARGET)