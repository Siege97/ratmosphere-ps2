EE_BIN = ratmosphere.elf
EE_OBJS = src/main.o src/game.o src/sprites.o src/scenery.o src/effects.o src/font.o src/font_atlas.o
EE_LIBS = -lgskit -ldmakit -lpad -lc -lkernel -lm
EE_INCS += -I$(PS2DEV)/gsKit/include
EE_LDFLAGS += -L$(PS2DEV)/gsKit/lib

all: $(EE_BIN)

clean:
	rm -f $(EE_BIN) $(EE_OBJS)

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
