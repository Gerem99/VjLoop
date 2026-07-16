# Attempt to load a config.make file.
# If none is found, project defaults in config.project.make will be used.
ifneq ($(wildcard config.make),)
	include config.make
endif

# make sure the the OF_ROOT location is defined
ifndef OF_ROOT
	OF_ROOT=../../..
endif

# ofxSyphon links against Syphon.framework but the OF makefile system never
# copies it into the app bundle, so every fresh build crashes at launch with
# "Library not loaded: @loader_path/../Frameworks/Syphon.framework" (the
# bundle's Frameworks dir is wiped and recreated by `afterplatform` on every
# build). Re-copy it after each build so the binary can find it at runtime.
PROJECT_AFTER = mkdir -p bin/$(BIN_NAME).app/Contents/Frameworks && cp -Rf $(OF_ROOT)/addons/ofxSyphon/libs/Syphon/lib/osx/Syphon.framework bin/$(BIN_NAME).app/Contents/Frameworks/

# call the project makefile!
include $(OF_ROOT)/libs/openFrameworksCompiled/project/makefileCommon/compile.project.mk
