EE_BIN = ratmosphere.elf
EE_OBJS = src/main.o src/game.o src/sprites.o src/scenery.o src/effects.o src/font.o src/font_atlas.o src/hudfont.o \
          src/audio.o src/audio_data.o audsrv_irx.o freesd_irx.o
EE_LIBS = -lgskit -ldmakit -lpad -lmtap -laudsrv -lpatches -lc -lkernel -lm
EE_INCS += -I$(PS2DEV)/gsKit/include
# variantes de vídeo: make VIDEO=VIDEO_480I  (entrelaçado 640x448)  ou  make VIDEO=VIDEO_640X240; sem VIDEO: 240p 320x240
ifdef VIDEO
EE_CFLAGS += -D$(VIDEO)
endif

# Ajuste de vídeo para TV de tubo (janela 4:3 quadrada deslocada 2 pixels à esquerda): ligado por padrão.
#   make NO_TV_ADJUST=1  -> desliga (janela larga do gsKit)      make TV_SHIFT=n -> outro deslocamento, em pixels de jogo
ifdef NO_TV_ADJUST
EE_CFLAGS += -DNO_TV_ADJUST
endif
ifdef TV_SHIFT
EE_CFLAGS += -DTV_SHIFT=$(TV_SHIFT)
endif

ifdef DIAG
EE_CFLAGS += -DDIAG
endif

ifdef DIAG_CORES
EE_CFLAGS += -DDIAG_CORES
endif

ifdef DIAG_UV
EE_CFLAGS += -DDIAG_UV
endif

ifdef NO_MTAP
EE_CFLAGS += -DNO_MTAP
endif

ifdef NO_AUDIO
EE_CFLAGS += -DNO_AUDIO
endif
EE_LDFLAGS += -L$(PS2DEV)/gsKit/lib

all: $(EE_BIN)

clean:
	rm -f $(EE_BIN) $(EE_OBJS) audsrv_irx.c freesd_irx.c

# módulo IOP do audsrv embutido no ELF (o ELF roda de qualquer lugar: OPL, pendrive, ULaunchELF)
audsrv_irx.c: $(PS2SDK)/iop/irx/audsrv.irx
	$(PS2SDK)/bin/bin2c $< $@ audsrv_irx

freesd_irx.c: $(PS2SDK)/iop/irx/freesd.irx
	$(PS2SDK)/bin/bin2c $< $@ freesd_irx

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
