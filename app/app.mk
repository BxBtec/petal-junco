# Reproductor para macOS 14 o posterior, Apple Silicon e Intel. Alcanza con las herramientas de línea de comandos de Xcode.
APP := $(B)/Junco.app
FUENTES := $(wildcard app/fuentes/*.swift)
ARQ := arm64 x86_64
MINIMO := 14.0
.PHONY: app abrir instalar probar-app FORZAR
$(B)/mac-%/libjunco.a $(B)/mac-%/junco: FORZAR
	$(MAKE) codec B=$(B)/mac-$* EXTRA="-arch $* -mmacosx-version-min=$(MINIMO) $(if $(filter x86_64,$*),-march=x86-64)"
FORZAR:
# «reproductor» y no «Junco»: el disco de macOS no distingue mayúsculas y pisaría al programa.
$(B)/mac-%/reproductor: $(FUENTES) codec/junco.h app/puente.h $(B)/mac-%/libjunco.a
	swiftc -O -swift-version 5 -suppress-warnings -target $*-apple-macos$(MINIMO) -module-name Junco -import-objc-header app/puente.h -Icodec $(FUENTES) $(B)/mac-$*/libjunco.a -lc++ -framework AppKit -framework AVFoundation -framework AudioToolbox -framework Accelerate -framework MediaPlayer -framework UniformTypeIdentifiers -o $@
$(B)/Junco.icns: app/Icono.swift
	rm -rf $(B)/Junco.iconset && mkdir -p $(B)/Junco.iconset
	swift app/Icono.swift $(B)/Junco.iconset
	iconutil --convert icns --output $@ $(B)/Junco.iconset
app: $(foreach a,$(ARQ),$(B)/mac-$(a)/reproductor $(B)/mac-$(a)/junco) $(B)/Junco.icns app/Info.plist
	rm -rf $(APP) && mkdir -p $(APP)/Contents/MacOS $(APP)/Contents/Resources
	lipo -create $(foreach a,$(ARQ),$(B)/mac-$(a)/reproductor) -output $(APP)/Contents/MacOS/Junco
	lipo -create $(foreach a,$(ARQ),$(B)/mac-$(a)/junco) -output $(APP)/Contents/MacOS/junco-cli
	cp app/Info.plist $(APP)/Contents/ && cp $(B)/Junco.icns $(APP)/Contents/Resources/
	codesign --force --deep --sign - --timestamp=none $(APP) && codesign --verify --deep --strict $(APP)
	@echo "Listo: $(APP)"
abrir: app
	open $(APP)
instalar: app
	rm -rf /Applications/Junco.app && cp -R $(APP) /Applications/ && open /Applications/Junco.app
probar-app: app
	$(APP)/Contents/MacOS/Junco --autoprueba
