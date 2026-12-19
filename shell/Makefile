# mc-launcher-ios6 shell - armv7s / iOS 6.1
# Requires: IOS_SDK (iPhoneOS6.1 SDK, tbd-patched), ldid vendored in tools/.
# Targets:
#   make            -> mclauncher.app (UIKit UI, jailbreak /Applications install)
#   make console    -> mclauncher (console bring-up binary)
#   make deb        -> ../deb (dpkg-deb path, macOS has no dpkg-deb; CI uses tools/mkdeb.sh)
#
IOSCC := $(abspath ../tools/ios-cc)
# ldid vendored in-repo (ProcursusTeam/ldid v2.1.5-procursus8 macosx x64) - no brew, no network.
LDID := $(or $(wildcard ../tools/ldid.macosx-x64),$(shell command -v ldid 2>/dev/null))
SDK     ?= $(IOS_SDK)
WARN     = -Wall -Wno-unused-function
# Framework stubs in the 6.1 SDK are REAL Mach-O dylibs (pre-tbd era), so -framework
# produces LC_LOAD_DYLIB -> dyld loads UIKit/Foundation at launch. -undefined
# dynamic_lookup is WRONG on iOS: dyld only resolves against ALREADY-loaded images.
FRAMEWORKS = -framework Foundation -framework UIKit -framework CoreFoundation -framework OpenGLES -framework QuartzCore
LDLIBS     = -lz
EXPORTS  = -Wl,-exported_symbols_list,exported-symbols.txt
UNDEF    = -Wl,-U,__tlv_bootstrap -Wl,-U,__tlv_atexit \
           -Wl,-U,_openat -Wl,-U,_fstatat -Wl,-U,_renameat -Wl,-U,_unlinkat
APP      = mclauncher.app
VER      = 0.2.0

define RETAG
	@# flip Mach-O cpusubtype 11 (ARM_V7S) -> 9 (ARM_V7) at header offset 8.
	@printf '\x09\x00\x00\x00' | dd of=$(1) bs=1 seek=8 count=4 conv=notrunc 2>/dev/null && echo "retagged $(1) to armv7"
endef

define SIGN
	@if [ -n "$(LDID)" ]; then $(LDID) -S../entitlements/launcher.entitlements $(1) && echo "signed $(1)"; else echo "SKIP sign $(1)"; fi
endef

.PHONY: all console deb clean

all: $(APP)/mclauncher

$(APP)/mclauncher: main.m AppDelegate.m HomeViewController.m JavaLauncher.c bridge_shim.m game_view_ios.m controls_view_ios.m jit_probe.c miniunzip.c pojav-ref/log.m
	@mkdir -p $(APP)
	$(IOSCC) $(WARN) -Ipojav-ref -c main.m -o main.o
	$(IOSCC) $(WARN) -Ipojav-ref -c AppDelegate.m -o AppDelegate.o
	$(IOSCC) $(WARN) -Ipojav-ref -c HomeViewController.m -o HomeViewController.o
	$(IOSCC) $(WARN) -Ipojav-ref -c JavaLauncher.c -o JavaLauncher.o
	$(IOSCC) $(WARN) -Ipojav-ref -c bridge_shim.m -o bridge_shim.o
	$(IOSCC) $(WARN) -Ipojav-ref -c game_view_ios.m -o game_view_ios.o
	$(IOSCC) $(WARN) -Ipojav-ref -c controls_view_ios.m -o controls_view_ios.o
	$(IOSCC) $(WARN) -Ipojav-ref -c jit_probe.c -o jit_probe.o
	$(IOSCC) $(WARN) -Ipojav-ref -c miniunzip.c -o miniunzip.o
	$(IOSCC) $(WARN) -Ipojav-ref -c pojav-ref/log.m -o log.o
	$(IOSCC) -o $(APP)/mclauncher main.o AppDelegate.o HomeViewController.o JavaLauncher.o bridge_shim.o game_view_ios.o controls_view_ios.o jit_probe.o miniunzip.o log.o $(FRAMEWORKS) $(UNDEF) $(EXPORTS) $(LDLIBS)
	cp Info.plist $(APP)/Info.plist
	cp icon.png icon@2x.png $(APP)/
	$(call RETAG,$(APP)/mclauncher)
	$(call SIGN,$(APP)/mclauncher)
	@rm -f main.o AppDelegate.o HomeViewController.o JavaLauncher.o log.o

console: JavaLauncher.c main.c
	$(IOSCC) $(WARN) -Ipojav-ref -c main.c -o main_c.o
	$(IOSCC) $(WARN) -Ipojav-ref -c JavaLauncher.c -o JavaLauncher_c.o
	$(IOSCC) $(WARN) -Ipojav-ref -c pojav-ref/log.m -o log_c.o
	$(IOSCC) -o mclauncher main_c.o JavaLauncher_c.o log_c.o -framework CoreFoundation -framework Foundation $(UNDEF)
	$(call RETAG,mclauncher)
	$(call SIGN,mclauncher)
	@rm -f main_c.o JavaLauncher_c.o log_c.o

deb: $(APP)/mclauncher
	@mkdir -p ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/DEBIAN \
	          ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/Applications
	@cp ../packaging/DEBIAN/control ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/DEBIAN/
	@cp ../packaging/DEBIAN/postinst ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/DEBIAN/
	@cp -r $(APP) ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/Applications/
	dpkg-deb --build ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm 2>/dev/null || \
	  echo "(dpkg-deb unavailable on macOS: build the deb on-device with dpkg, or scp the .app dir to /Applications)"

clean:
	rm -rf $(APP) mclauncher *.o ../deb
