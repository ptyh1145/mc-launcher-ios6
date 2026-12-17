# mc-launcher-ios6 shell — armv7s / iOS 6.1
# Requires: IOS_SDK (iPhoneOS6.1 SDK, tbd-patched), ldid on PATH.
# Targets:
#   make            -> mclauncher.app (UIKit UI, jailbreak /Applications install)
#   make console    -> mclauncher (console bring-up binary)
#   make deb        -> ../deb/com.qw.mclauncher_0.2.0_iphoneos-arm.deb
#
CC      ?= $(abspath ../tools/ios-cc)
LDID    ?= ldid
SDK     ?= $(IOS_SDK)
WARN     = -Wall -Wno-unused-function
UNDEF    = -Wl,-U,__tlv_bootstrap -Wl,-U,__tlv_atexit \
           -Wl,-U,_openat -Wl,-U,_fstatat -Wl,-U,_renameat -Wl,-U,_unlinkat
APP      = mclauncher.app
VER      = 0.2.0

.PHONY: all console deb clean

all: $(APP)/mclauncher deb

$(APP)/mclauncher: main.m AppDelegate.m HomeViewController.m JavaLauncher.c pojav-ref/log.m
	@mkdir -p $(APP)
	$(CC) $(WARN) -Ipojav-ref -c main.m -o main.o && \
	$(CC) $(WARN) -Ipojav-ref -c AppDelegate.m -o AppDelegate.o && \
	$(CC) $(WARN) -Ipojav-ref -c HomeViewController.m -o HomeViewController.o && \
	$(CC) $(WARN) -Ipojav-ref -c JavaLauncher.c -o JavaLauncher.o && \
	$(CC) $(WARN) -Ipojav-ref -c pojav-ref/log.m -o log.o
	$(CC) -o $(APP)/mclauncher main.o AppDelegate.o HomeViewController.o JavaLauncher.o log.o \
	  -framework Foundation -framework UIKit $(UNDEF)
	cp Info.plist $(APP)/Info.plist
	$(LDID) -S../entitlements/launcher.entitlements $(APP)/mclauncher
	@rm -f main.o AppDelegate.o HomeViewController.o JavaLauncher.o log.o

console: JavaLauncher.c main.c
	$(CC) $(WARN) -Ipojav-ref -c main.c -o main_c.o && \
	$(CC) $(WARN) -Ipojav-ref -c JavaLauncher.c -o JavaLauncher_c.o && \
	$(CC) $(WARN) -Ipojav-ref -c pojav-ref/log.m -o log_c.o
	$(CC) -o mclauncher main_c.o JavaLauncher_c.o log_c.o $(UNDEF)
	$(LDID) -S../entitlements/launcher.entitlements mclauncher
	@rm -f main_c.o JavaLauncher_c.o log_c.o

deb: $(APP)/mclauncher
	@mkdir -p ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/DEBIAN \
	          ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/Applications
	@cp -r ../packaging/DEBIAN/control ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/DEBIAN/
	@mkdir -p ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/Applications
	@cp -r $(APP) ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm/Applications/
	dpkg-deb --build ../deb/com.qw.mclauncher_$(VER)_iphoneos-arm 2>/dev/null || \
	  echo "(dpkg-deb 不可用时用 iOS 端 dpkg 打包；app 目录可直接 scp 到 /Applications)"

clean:
	rm -rf $(APP) mclauncher *.o ../deb
