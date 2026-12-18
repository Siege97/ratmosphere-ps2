EE_BIN = ratmosphere.elf
EE_OBJS = src/main.o src/game.o src/sprites.o src/scenery.o src/effects.o src/font.o src/font_atlas.o \
          src/audio.o src/audio_data.o audsrv_irx.o freesd_irx.o
EE_LIBS = -lgskit -ldmakit -lpad -lmtap -laudsrv -lpatches -lc -lkernel -lm
EE_INCS += -I$(PS2DEV)/gsKit/include
# variantes de vídeo: make VIDEO=VIDEO_480I  (entrelaçado 640x448)  ou  make VIDEO=VIDEO_640X240; sem VIDEO: 240p 320x240
ifdef VIDEO
EE_CFLAGS += -D$(VIDEO)
endif

# TV de tubo que corta as laterais: make TV_VCK=8 (8 unidades de vídeo por pixel = 4:3 quadrado, sem a sobra do gsKit)
ifdef TV_VCK
EE_CFLAGS += -DTV_VCK=$(TV_VCK)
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
