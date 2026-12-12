# =====================================================================
# Balatro PS2 - build for the real console (PS2SDK + gsKit).
#   make deps     fetch Lua 5.1.5 (the same Lua version the DS game was written for)
#   make          -> BALATRO.ELF
#   make iso      -> dist/SLUS_000.00.Balatro_PS2.iso  (needs build/BALATRO.PAK, see README)
# Run inside the ps2dev toolchain (docker: ps2dev/ps2dev) or any machine with $PS2DEV/$PS2SDK.
# =====================================================================
EE_BIN  = BALATRO.ELF
LUA_DIR = third_party/lua51
LUA_SRC = lapi lcode ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes lparser lstate lstring \
          ltable ltm lundump lvm lzio lauxlib lbaselib ldblib liolib lmathlib loslib lstrlib ltablib \
          loadlib linit
EE_OBJS = ps2/main_ps2.o ps2/gfx_gskit.o ps2/bind.o ps2/runner.o ps2/pak.o ps2/snd.o \
          $(addprefix $(LUA_DIR)/,$(addsuffix .o,$(LUA_SRC)))

EE_INCS   += -Ips2 -I$(LUA_DIR) -I$(PS2DEV)/gsKit/include -I$(PS2SDK)/ports/include
EE_CFLAGS += -O2 -DNDEBUG
EE_LDFLAGS += -L$(PS2DEV)/gsKit/lib -L$(PS2SDK)/ports/lib

# Libraries. If your ps2sdk has no ps2_drivers, build with:  make NO_PS2_DRIVERS=1
ifdef NO_PS2_DRIVERS
EE_CFLAGS += -DNO_PS2_DRIVERS
EE_LIBS = -lgskit -ldmakit -lpad -lmc -ldebug -lm -lc -lkernel
else
EE_LIBS = -lgskit -ldmakit -lps2_drivers -laudsrv -lpad -lmc -lfileXio -lpatches -ldebug -lm -lc -lkernel
endif

all: $(EE_BIN)

deps:
	sh tools/fetch_lua.sh

iso: $(EE_BIN)
	python3 tools/make_iso.py $(EE_BIN) build/BALATRO.PAK dist

clean:
	rm -f $(EE_BIN) ps2/*.o $(LUA_DIR)/*.o

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
