CC ?= clang
CFLAGS ?= -O2 -fno-strict-aliasing -fwrapv -w
V = vendor/kegs
CORE = sim65816 engine_c moremem config adb iwm smartport clock video sound doc scc paddles woz dynapro \
       dyna_type dyna_validate dyna_filt applesingle unshk undeflate debugger mockingboard voc \
       joystick_driver sound_driver compile_time
OBJS = $(patsubst %,build/%.o,$(CORE)) build/nulldriver.o build/png.o build/headless.o

all: build/cgh
build/cgh: $(OBJS)
	$(CC) -o $@ $(OBJS) -lm
build/%.o: $(V)/%.c $(V)/*.h
	@mkdir -p build && $(CC) $(CFLAGS) -I$(V) -c $< -o $@
build/%.o: src/%.c $(V)/*.h src/png.h
	@mkdir -p build && $(CC) $(CFLAGS) -I$(V) -Isrc -c $< -o $@
check: build/cgh
	python3 tests/test_headless.py
clean:
	rm -rf build
.PHONY: all check clean
