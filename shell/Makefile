# mc-launcher-ios6 shell — armv7s / iOS 6.1
# Requires: IOS_SDK (path to the iPhoneOS6.1 SDK; tbd-patched per jdk8 repo docs), tools/ios-cc on PATH or MCL6_CC set.
# The shell binary is console-style for now (jailbreak: run via ssh / app later).
#
#   make IOS_SDK=/path/to/iPhoneOS6.1.sdk
#
CC      ?= $(abspath ../tools/ios-cc)
LDID    ?= ldid
SDK     ?= $(IOS_SDK)
WARN     = -Wall -Wno-unused-function
SRC      = main.c JavaLauncher.c pojav-ref/log.m
OBJ      = $(SRC:.c=.o)
OBJ      := $(SRC:.m=.o)
OUT      = mclauncher

.PHONY: all sign clean run

all: $(OUT) sign

$(OUT): $(OBJ)
	$(CC) $(WARN) -o $@ $(OBJ) \
	  -Wl,-U,__tlv_bootstrap -Wl,-U,__tlv_atexit \
	  -Wl,-U,_openat -Wl,-U,_fstatat -Wl,-U,_renameat -Wl,-U,_unlinkat

%.o: %.c
	$(CC) $(WARN) -Ipojav-ref -c $< -o $@

sign: $(OUT)
	$(LDID) -S../entitlements/launcher.entitlements $(OUT)

run:
	@echo "deploy: scp $(OUT) root@<device>:/var/mobile/bin/ && ./$(OUT)"

clean:
	rm -f $(OBJ) $(OUT)
