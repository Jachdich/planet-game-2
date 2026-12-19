SOURCES := $(shell find src/ -name "*.c")
OBJECTS := $(patsubst src/%,obj/%,$(SOURCES:.c=.o))
WEB_OBJECTS := $(patsubst src/%,obj/%,$(SOURCES:.c=.web.o))
HEADERS := $(shell find include/ -name "*.h")

LIBS := -L. -lGL -lm -lpthread -ldl -lrt -lX11 libraylib.a
CFLAGS := -Wall -Wextra -O3 -g -ggdb -ffunction-sections -fdata-sections --std=c2x -fdiagnostics-color=always

main: $(OBJECTS) libraylib.a
	gcc -o $@ $(OBJECTS) $(LIBS) -Wl,--gc-sections -flto

obj/%.web.o: src/%.c $(HEADERS)
	@mkdir -p obj
	emcc -o $@ -c $< $(CFLAGS) -DPLATFORM_WEB

obj/%.o: src/%.c $(HEADERS)
	@mkdir -p obj
	gcc -c -o $@ $< $(CFLAGS)

web: $(WEB_OBJECTS) $(HEADERS)
	emcc -o main.html $(WEB_OBJECTS) libraylib.web.a -Os -Wall -L. -s USE_GLFW=3 --shell-file raylib/src/shell.html -DPLATFORM_WEB

clean:
	rm -rf main obj

.PHONY: clean
