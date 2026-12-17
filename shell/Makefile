# mc-launcher-ios6 shell 閳?armv7s / iOS 6.1
# Requires: IOS_SDK (iPhoneOS6.1 SDK, tbd-patched), ldid on PATH.
# Targets:
#   make            -> mclauncher.app (UIKit UI, jailbreak /Applications install)
#   make console    -> mclauncher (console bring-up binary)
#   make deb        -> ../deb/com.qw.mclauncher_0.2.0_iphoneos-arm.deb
#
IOSCC := $(abspath ../tools/ios-cc)
# ldid vendored in-repo (ProcursusTeam/ldid v2.1.5-procursus8 macosx x64) — no brew, no network.
# CI does `chmod +x tools/ldid.macosx-x64`. Fallback to PATH ldid if the vendored file is absent.
LDID := $(or $(wildcard ../tools/ldid.macosx-x64),$(shell command -v ldid 2>/dev/null))
SDK     ?= $(IOS_SDK)
WARN     = -Wall -Wno-unused-function
UNDEF    = -Wl,-U,__tlv_bootstrap -Wl,-U,__tlv_atexit \
           -Wl,-U,_openat -Wl,-U,_fstatat -Wl,-U,_renameat -Wl,-U,_unlinkat
APP      = mclauncher.app
VER      = 0.2.0

define SIGN
	@if [ -n "$(LDID)" ]; then $(LDID) -S../entitlements/launcher.entitlements $(1) \
	  && echo "signed $(1)"; else echo "SKIP sign $(1) (no ldid; AppSync on-device handles it)"; fi
endef

.PHONY: all console deb clean

all: $(APP)/mclauncher

$(APP)/mclauncher: main.m AppDelegate.m HomeViewController.m JavaLauncher.c pojav-ref/log.m
	@mkdir -p $(APP)
	$(IOSCC) $(WARN) -Ipojav-ref -c main.m -o main.o && \
	$(IOSCC) $(WARN) -Ipojav-ref -c AppDelegate.m -o AppDelegate.o && \
	$(IOSCC) $(WARN) -Ipojav-ref -c HomeViewController.m -o HomeViewController.o && \
	$(IOSCC) $(WARN) -Ipojav-ref -c JavaLauncher.c -o JavaLauncher.o && \
	$(IOSCC) $(WARN) -Ipojav-ref -c pojav-ref/log.m -o log.o
	$(IOSCC) -o $(APP)/mclauncher main.o AppDelegate.o HomeViewController.o JavaLauncher.o log.o \
	  -Wl,-undefined,dynamic_lookup $(UNDEF)
	cp Info.plist $(APP)/Info.plist
	$(call SIGN,$(APP)/mclauncher)
	@rm -f main.o AppDelegate.o HomeViewController.o JavaLauncher.o log.o

console: JavaLauncher.c main.c
	$(IOSCC) $(WARN) -Ipojav-ref -c main.c -o main_c.o && \
	$(IOSCC) $(WARN) -Ipojav-ref -c JavaLauncher.c -o JavaLauncher_c.o && \
	$(IOSCC) $(WARN) -Ipojav-ref -c pojav-ref/log.m -o log_c.o
	$(IOSCC) -o mclauncher main_c.o JavaLauncher_c.o log_c.o -Wl,-undefined,dynamic_lookup $(UNDEF)
	$(call SIGN,mclauncher)
	@rm -f main_c.o JavaLauncher_c.o log_c.o

deb: $(APP)/mclauncher
	@mkdir -p ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/DEBIAN \
	          ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/Applications
	@cp -r ../packaging/DEBIAN/control ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/DEBIAN/
	@mkdir -p ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/Applications
	@cp -r $(APP) ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/Applications/
	dpkg-deb --build ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm 2>/dev/null || \
	  echo "(dpkg-deb 娑撳秴褰查悽銊︽閻?iOS 缁?dpkg 閹垫挸瀵橀敍娌榩p 閻╊喖缍嶉崣顖滄纯閹?scp 閸?/Applications)"

clean:
	rm -rf $(APP) mclauncher *.o ../deb
