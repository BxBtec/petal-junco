// La ventana: arriba el equipo, abajo la lista o el conversor. La línea que los separa es el avance de la obra.
import AppKit
import MediaPlayer
import UniformTypeIdentifiers

final class Fondo: Vista {
    var alRecibir: ([URL]) -> Void = { _ in }
    override var mouseDownCanMoveWindow: Bool { true }
    override init(frame: NSRect) { super.init(frame: frame); registerForDraggedTypes([.fileURL]) }
    required init?(coder: NSCoder) { nil }
    override func draw(_ r: NSRect) { Color.frente.setFill(); r.fill() }
    override func draggingEntered(_ d: NSDraggingInfo) -> NSDragOperation { .copy }
    override func performDragOperation(_ d: NSDraggingInfo) -> Bool {
        let u = d.draggingPasteboard.readObjects(forClasses: [NSURL.self], options: [.urlReadingFileURLsOnly: true]) as? [URL] ?? []
        alRecibir(u); return !u.isEmpty
    }
}

final class Control: NSObject, NSWindowDelegate, NSSearchFieldDelegate, NSMenuItemValidation, NSUserInterfaceValidations {
    static let ancho: CGFloat = 760, equipo: CGFloat = 362
    let motor = Motor(), lista = Lista(), conversor = Conversor()
    let ventana: NSWindow, fondo = Fondo(), disco = Disco(frame: NSRect(x: 0, y: 0, width: 342, height: Disco.lado)), graficos = Graficos()
    private let titulo = rotulo(Letra.texto(20, .semibold), Color.tinta), autor = rotulo(Letra.texto(13), Color.suave)
    private let reloj = rotulo(Letra.cifra(40), Color.tinta), avance = Riel("Avance"), volumen = Riel("Volumen")
    fileprivate let modos = Pestanas(["Bandas", "Curva", "Mapa", "Estéreo"], 11.5), secciones = Pestanas(["Lista", "Conversor"], 13)
    private var bPlay: Tecla!, bAzar: Tecla!, bRepetir: Tecla!, bLista: Tecla!
    private let tabla: TablaLista, tablaC: TablaConversor, buscar = NSSearchField(), resumen = rotulo(Letra.texto(12), Color.suave), vacio = NSTextField(wrappingLabelWithString: "")
    private var bAgregar: Palabra!, bConvertir: Palabra!, bEmpezar: Palabra!, bLimpiar: Palabra!, donde = NSPopUpButton(), perfil = NSPopUpButton(), pasar = NSButton(checkboxWithTitle: "Pasar a la lista", target: nil, action: nil)
    private var link: CADisplayLink?, cuando = 0.0, pulso: Timer?, resta = false, obras: [URL: Obra] = [:], ordenObras: [URL] = [], midiendo = 0, plegada = false, altoLista: CGFloat = 300
    private var relevos: [(Pista, Pista)] = []
    private var mostrada: Pista?, tapa: NSImage?
    private let memoria = UserDefaults.standard

    override init() {
        tabla = TablaLista(lista); tablaC = TablaConversor(conversor)
        ventana = NSWindow(contentRect: NSRect(x: 0, y: 0, width: Control.ancho, height: 680), styleMask: [.titled, .closable, .miniaturizable, .resizable, .fullSizeContentView], backing: .buffered, defer: false)
        super.init()
        ventana.title = "Junco"; ventana.titleVisibility = .hidden; ventana.titlebarAppearsTransparent = true; ventana.isReleasedWhenClosed = false; ventana.delegate = self
        ventana.contentView = fondo; ventana.backgroundColor = Color.frente
        limites()
        armar(); ventana.center(); ventana.setFrameAutosaveName("principal")
        plegada = ventana.contentLayoutRect.height < 420 && ventana.frame.height < 420; bLista.encendida = !plegada; limites()
        conectar()
    }
    private func limites() {
        let h = plegada ? Control.equipo : Control.equipo + 150
        ventana.contentMinSize = NSSize(width: Control.ancho, height: h); ventana.contentMaxSize = NSSize(width: Control.ancho, height: plegada ? h : 4000)
    }

    private func armar() {
        let x: CGFloat = 384, w = Control.ancho - x - 24
        func poner(_ v: NSView, _ r: NSRect) { v.frame = r; fondo.addSubview(v) }
        poner(disco, NSRect(x: 22, y: 36, width: 342, height: Disco.lado))
        poner(titulo, NSRect(x: x, y: 34, width: w, height: 26)); poner(autor, NSRect(x: x, y: 61, width: w, height: 18))
        poner(graficos, NSRect(x: x-4, y: 92, width: w+8, height: 158))
        poner(modos, NSRect(x: x+20, y: 254, width: modos.frame.width, height: 22))
        poner(reloj, NSRect(x: x-2, y: 304, width: 150, height: 48))
        let b = [Tecla("backward.end.fill", "Anterior (Z)", 15, self, #selector(anterior)), Tecla("play.fill", "Reproducir (espacio)", 21, self, #selector(alternar)), Tecla("forward.end.fill", "Siguiente (B)", 15, self, #selector(siguiente))]
        bPlay = b[1]
        for (i, t) in b.enumerated() { poner(t, NSRect(x: x + 140 + CGFloat(i)*42, y: 292, width: 40, height: 40)) }
        let parlante = NSImageView(image: NSImage(systemSymbolName: "speaker.wave.2.fill", accessibilityDescription: nil)!.withSymbolConfiguration(.init(pointSize: 10, weight: .regular))!); parlante.contentTintColor = Color.suave
        poner(parlante, NSRect(x: x+274, y: 304, width: 18, height: 16)); poner(volumen, NSRect(x: x+294, y: 300, width: w-294, height: 24))
        let zona = NSClickGestureRecognizer(target: self, action: #selector(girarReloj)); reloj.addGestureRecognizer(zona); reloj.toolTip = "Tocá para ver lo que falta"; reloj.stringValue = "0:00"
        avance.marca = false; poner(avance, NSRect(x: 0, y: Control.equipo - 12, width: Control.ancho, height: 20))
        let y = Control.equipo + 12
        poner(secciones, NSRect(x: 24, y: y, width: secciones.frame.width, height: 22))
        bAzar = Tecla("shuffle", "Al azar (S)", 12, chica: true, self, #selector(azar)); bRepetir = Tecla("repeat", "Repetir (R)", 12, chica: true, self, #selector(repetir)); bLista = Tecla("list.bullet", "Mostrar u ocultar la lista (⌘L)", 12, chica: true, self, #selector(plegar))
        poner(bLista, NSRect(x: Control.ancho-24-26, y: 6, width: 26, height: 24)); poner(bRepetir, NSRect(x: Control.ancho-24-26, y: y-2, width: 26, height: 26)); poner(bAzar, NSRect(x: Control.ancho-24-56, y: y-2, width: 26, height: 26))
        buscar.placeholderString = "Buscar en la lista"; buscar.controlSize = .small; buscar.font = Letra.texto(12); buscar.delegate = self; buscar.focusRingType = .none
        poner(buscar, NSRect(x: Control.ancho-24-56-200, y: y, width: 188, height: 22))
        fondo.addSubview(tabla.vista.marco); fondo.addSubview(tablaC.vista.marco)
        vacio.textColor = Color.suave; vacio.font = Letra.texto(13); vacio.alignment = .center; vacio.isSelectable = false; fondo.addSubview(vacio); vacio.unregisterDraggedTypes()
        bAgregar = Palabra("Agregar…", self, #selector(agregar)); bConvertir = Palabra("Convertir a .petal", self, #selector(convertirSeleccion)); bEmpezar = Palabra("Convertir", self, #selector(empezar)); bEmpezar.fuerte = true; bLimpiar = Palabra("Limpiar", self, #selector(limpiar))
        for v in [bAgregar!, bConvertir!, bEmpezar!, bLimpiar!, resumen, donde, perfil, pasar] { fondo.addSubview(v) }
        donde.addItems(withTitles: ["Junto al original", "Elegir carpeta…"]); perfil.addItems(withTitles: ["Normal", "Fuerte", "Compacto"])
        donde.toolTip = "Dónde guardar los .petal"; perfil.toolTip = "Fuerte ocupa una o dos décimas menos y tarda más en comprimir. Compacto ocupa cerca de 5 % menos que Normal, pero saltar dentro de la obra cuesta más."
        for p in [donde, perfil] { p.controlSize = .small; p.font = Letra.texto(12); p.target = self }
        donde.action = #selector(elegirDonde); perfil.action = #selector(elegirPerfil); pasar.font = Letra.texto(12); pasar.controlSize = .small; pasar.state = .on; pasar.toolTip = "Al terminar, cada .petal reemplaza al original en la lista de reproducción. Los archivos originales quedan donde están."
        acomodar()
    }
    private func acomodar() {
        let h = fondo.bounds.height, y = Control.equipo + 44, pie = h - 40, conv = secciones.elegida == 1
        for v in [tabla.vista.marco, tablaC.vista.marco] { v.frame = NSRect(x: 0, y: y, width: Control.ancho, height: max(0, pie - y - 6)) }
        for t in [tabla.vista, tablaC.vista] { t.marco.contentInsets = NSEdgeInsets(top: 0, left: 0, bottom: 0, right: 0); ajustar(t) }
        vacio.frame = NSRect(x: 130, y: y + max(10, (pie-y)/2 - 34), width: 500, height: 60)
        let oculta = plegada
        for v in [secciones, bAzar!, bRepetir!] as [NSView] { v.isHidden = oculta }
        buscar.isHidden = oculta || conv; tabla.vista.marco.isHidden = oculta || conv; tablaC.vista.marco.isHidden = oculta || !conv
        for v in [bAgregar!, bConvertir!] { v.isHidden = oculta || (conv && v === bConvertir) }
        resumen.isHidden = oculta || conv
        for v in [bEmpezar!, bLimpiar!, donde, perfil, pasar] as [NSView] { v.isHidden = oculta || !conv }
        func medir(_ b: Palabra) -> CGFloat { b.intrinsicContentSize.width }
        bAgregar.frame = NSRect(x: 24, y: pie, width: medir(bAgregar), height: 26)
        bConvertir.frame = NSRect(x: Control.ancho-24-medir(bConvertir), y: pie, width: medir(bConvertir), height: 26)
        resumen.frame = NSRect(x: bAgregar.frame.maxX+14, y: pie+5, width: bConvertir.frame.minX - bAgregar.frame.maxX - 28, height: 17)
        bLimpiar.frame = NSRect(x: bAgregar.frame.maxX+8, y: pie, width: medir(bLimpiar), height: 26)
        bEmpezar.frame = NSRect(x: Control.ancho-24-medir(bEmpezar), y: pie, width: medir(bEmpezar), height: 26)
        perfil.frame = NSRect(x: bEmpezar.frame.minX - 106, y: pie+2, width: 94, height: 22)
        donde.frame = NSRect(x: perfil.frame.minX - 166, y: pie+2, width: 160, height: 22)
        pasar.frame = NSRect(x: donde.frame.minX - 124, y: pie+4, width: 120, height: 18)
        refrescarPie()
    }
    private func ajustar(_ t: Tabla) {
        // La columna sin ancho fijo toma lo que sobra.
        let libre = t.tableColumns.first { $0.resizingMask != [] }!, otras = t.tableColumns.filter { $0 !== libre }.reduce(0) { $0 + $1.width + 6 }
        for c in t.tableColumns where c !== libre { c.width = c.minWidth }
        libre.width = Control.ancho - otras - 6 - 24
    }
    func windowDidResize(_ n: Notification) { if !plegada { altoLista = fondo.bounds.height - Control.equipo }; acomodar() }

    private func conectar() {
        fondo.alRecibir = { [weak self] in self?.recibir($0) }
        tabla.alRecibir = { [weak self] u, i in self?.sumar(u, en: i, sonar: false) }
        tabla.alMover = { [weak self] in self?.cambioLista() }
        tabla.vista.alBorrar = { [weak self] in self?.quitar() }; tabla.vista.alEntrar = { [weak self] in self?.sonarSeleccion() }
        tabla.vista.target = self; tabla.vista.doubleAction = #selector(sonarSeleccion)
        tablaC.vista.alBorrar = { [weak self] in guard let s = self else { return }; s.conversor.quitar(s.tablaC.vista.selectedRowIndexes) }
        tablaC.vista.alEntrar = { [weak self] in self?.verResultado() }; tablaC.vista.target = self; tablaC.vista.doubleAction = #selector(verResultado)
        let m = NSMenu()
        for (t, a) in [("Reproducir", #selector(sonarSeleccion)), ("Mostrar en Finder", #selector(enFinder)), ("-", nil), ("Convertir a .petal", #selector(convertirSeleccion)), ("Exportar a WAV…", #selector(exportar)), ("-", nil), ("Quitar de la lista", #selector(quitar))] as [(String, Selector?)] {
            if let a { m.addItem(withTitle: t, action: a, keyEquivalent: "").target = self } else { m.addItem(.separator()) }
        }
        tabla.vista.menu = m
        disco.alSaltar = { [weak self] in self?.saltar($0) }; graficos.alSaltar = disco.alSaltar; disco.alTocarCentro = { [weak self] in self?.alternar() }
        avance.alMover = { [weak self] v, fin in guard let s = self else { return }; if fin { s.saltar(v) } else { s.pintarLugar() } }
        avance.descripcion = { [weak self] v in tiempo(v*(self?.lista.actual?.duracion ?? 0)) }
        volumen.alMover = { [weak self] v, _ in self?.motor.volumen = Float(v*v); self?.memoria.set(v, forKey: "volumen") }
        let v = memoria.object(forKey: "volumen") as? Double ?? 0.85; volumen.valor = v; motor.volumen = Float(v*v)
        modos.alElegir = { [weak self] in self?.modo($0) }; modo(memoria.integer(forKey: "modo"))
        secciones.alElegir = { [weak self] _ in self?.acomodar() }
        lista.azar = memoria.bool(forKey: "azar"); lista.repetir = Lista.Repetir(rawValue: memoria.integer(forKey: "repetir")) ?? .no; teclas()
        lista.alCargar = { [weak self] in self?.pedirRefresco() }
        conversor.alCambiar = { [weak self] in self?.tablaC.vista.reloadData(); self?.acomodar() }
        conversor.alTerminar = { [weak self] in self?.terminoConversion($0) }
        motor.alTerminar = { [weak self] in self?.estado() }
        motor.alFallar = { [weak self] p, e in
            guard let s = self else { return }
            p.error = e; s.tabla.rehacer()
            if let q = s.lista.vecina(1, pedida: false), q !== p { s.sonar(q) } else { s.estado() }
        }
        link = graficos.displayLink(target: self, selector: #selector(cuadro)); link!.add(to: .main, forMode: .common); link!.isPaused = true; link!.preferredFrameRateRange = CAFrameRateRange(minimum: 20, maximum: 30, preferred: 30)
        pulso = Timer(timeInterval: 0.2, repeats: true) { [weak self] _ in self?.latido() }; RunLoop.main.add(pulso!, forMode: .common)
        ventana.initialFirstResponder = tabla.vista; mandos(); mostrar(nil); tabla.rehacer(); refrescarPie()
        NSEvent.addLocalMonitorForEvents(matching: .keyDown) { [weak self] e in self?.tecla(e) == true ? nil : e }
    }

    // MARK: Reproducción
    func sonar(_ p: Pista, par: Int = 0) { lista.actual = p; motor.reproducir(p, par: par); mostrar(p); estado(); tabla.rehacer(); tabla.mostrar(p) }
    @objc func alternar() {
        if motor.sonando { motor.pausar() }
        else if motor.lugar() != nil, let a = lista.actual, a.error == nil { motor.seguir() }
        else if let i = tabla.seleccion.first { sonar(lista.pistas[i]) } else if let p = lista.pistas.first(where: { $0.error == nil }) { sonar(p) } else { agregar() }
        estado()
    }
    @objc func detener() { motor.detener(); estado(); pintarLugar() }
    @objc func anterior() {
        // Como en cualquier equipo: a los pocos segundos vuelve al comienzo; al principio, va a la anterior.
        if let l = motor.lugar(), let a = lista.actual, Double(l.par) > 3*max(1, a.hz) || lista.vecina(-1, pedida: true) == nil { saltar(0); return }
        if let p = lista.vecina(-1, pedida: true) { ir(p) }
    }
    @objc func siguiente() { if let p = lista.vecina(1, pedida: true) { ir(p) } }
    private func ir(_ p: Pista) { if motor.sonando { sonar(p) } else { lista.actual = p; motor.preparar(p); mostrar(p); estado(); tabla.rehacer(); tabla.mostrar(p) } }
    func saltar(_ f: Double) { guard let a = lista.actual, a.duracion > 0 else { return }; motor.saltar(Int(f*a.duracion*a.hz)); pintarLugar(); ahora() }
    private func correr(_ s: Double) { guard let a = lista.actual, a.duracion > 0, let l = motor.lugar() else { return }; saltar(min(1, max(0, (Double(l.par)/a.hz + s)/a.duracion))) }
    private func estado() {
        relevar()
        motor.proxima = motor.sonando ? lista.vecina(1, pedida: false) : nil
        bPlay.poner(motor.sonando ? "pause.fill" : "play.fill", motor.sonando ? "Pausar (espacio)" : "Reproducir (espacio)")
        cuando = 0; link?.isPaused = false; ahora()
    }
    private func latido() {
        guard let l = motor.lugar() else { return }
        if motor.sonando, l.pista !== lista.actual { lista.actual = l.pista; mostrar(l.pista); tabla.rehacer(); tabla.mostrar(l.pista); estado() }
        pintarLugar()
    }
    @objc private func cuadro(_ d: CADisplayLink) {
        let dt = cuando == 0 ? 1/60 : min(0.1, d.timestamp - cuando); cuando = d.timestamp
        if !graficos.vivo.avanzar(motor, dt) { link?.isPaused = true }
        if graficos.modo != .mapa || motor.sonando { graficos.needsDisplay = true }
    }
    private func pintarLugar() {
        guard let a = lista.actual, let l = motor.lugar(), a.duracion > 0 else { reloj.stringValue = "0:00"; avance.valor = 0; avance.activo = false; disco.avance = nil; return }
        let u = avance.arrastrando ? avance.valor : min(1, Double(l.par)/a.hz/a.duracion), s = u*a.duracion
        let t = resta ? "−" + tiempo(a.duracion - s) : tiempo(s); if reloj.stringValue != t { reloj.stringValue = t; reloj.font = Letra.cifra(t.count > 6 ? 30 : 40) }
        avance.activo = true; if !avance.arrastrando { avance.valor = u }; graficos.avance = u; disco.avance = u
    }
    @objc private func girarReloj() { resta.toggle(); reloj.toolTip = resta ? "Tocá para ver lo que va" : "Tocá para ver lo que falta"; pintarLugar() }

    private func mostrar(_ p: Pista?) {
        let otra = p !== mostrada; mostrada = p
        titulo.stringValue = p?.titulo ?? "Junco"; titulo.toolTip = p?.titulo
        autor.stringValue = p.map { [$0.artista, $0.album].filter { !$0.isEmpty }.joined(separator: " · ") } ?? "Música sin pérdida"
        ventana.title = p.map { $0.titulo } ?? "Junco"
        disco.renglones = p.map { [$0.tipo.uppercased(), $0.bits > 0 ? "\($0.bits) bits · \(numero($0.hz/1000, $0.hz.truncatingRemainder(dividingBy: 1000) == 0 ? 0 : 1)) kHz" : "\($0.kbps) kbit/s", $0.duracion > 0 ? tiempo($0.duracion) : ""] } ?? ["JUNCO", "33⅓", ""]
        guard otra else { return }
        disco.obra = nil; graficos.obra = nil; disco.tapa = nil; tapa = nil; midiendo += 1
        guard let p else { pintarLugar(); return }
        if let o = obras[p.url] { disco.obra = o; graficos.obra = o }
        let t = midiendo, u = p.url, falta = obras[u] == nil
        DispatchQueue.global(qos: .userInitiated).async { [weak self] in
            let img = Etiquetas.leer(u).tapa.flatMap { NSImage(data: $0) }
            DispatchQueue.main.async { guard let s = self, s.midiendo == t else { return }; s.tapa = img; s.disco.tapa = img; s.ahora() }
            guard falta, let o = try? Obra.medir(u, seguir: { DispatchQueue.main.sync { self?.midiendo == t } }) else { return }
            DispatchQueue.main.async {
                guard let s = self else { return }
                s.obras[u] = o; s.ordenObras.append(u); if s.ordenObras.count > 6 { s.obras[s.ordenObras.removeFirst()] = nil }
                if s.midiendo == t { s.disco.obra = o; s.graficos.obra = o }
            }
        }
        pintarLugar()
    }

    // MARK: Lista
    func recibir(_ u: [URL]) {
        if !plegada && secciones.elegida == 1 { conversor.agregar(Lista.expandir(u)) } else { sumar(u, en: nil, sonar: lista.pistas.isEmpty) }
    }
    func sumar(_ u: [URL], en i: Int?, sonar q: Bool) {
        let n = lista.agregar(u, en: i); cambioLista()
        if q, let p = n.first { sonar(p) }
    }
    private func cambioLista() { tabla.rehacer(); lista.recordar(); if motor.sonando { motor.proxima = lista.vecina(1, pedida: false) }; refrescarPie() }
    private var refrescoPedido = false
    private func pedirRefresco() {
        guard !refrescoPedido else { return }; refrescoPedido = true
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.1) { [self] in refrescoPedido = false; tabla.rehacer(); refrescarPie(); lista.recordar(); if let m = mostrada { mostrar(m); pintarLugar(); ahora() } }
    }
    private func refrescarPie() {
        let conv = secciones.elegida == 1, n = lista.pistas.count, s = lista.pistas.reduce(0) { $0 + $1.duracion }, b = lista.pistas.reduce(Int64(0)) { $0 + $1.bytes }
        resumen.stringValue = n == 0 ? "" : "\(n) \(n == 1 ? "obra" : "obras") · \(tiempo(s)) · \(peso(b))"
        bEmpezar.title = conversor.andando ? "Cancelar" : conversor.pendientes > 0 ? "Convertir \(conversor.pendientes)" : "Convertir"; bEmpezar.isEnabled = conversor.andando || conversor.pendientes > 0; bEmpezar.needsDisplay = true
        bLimpiar.isEnabled = !conversor.andando && !conversor.trabajos.isEmpty; perfil.isEnabled = !conversor.andando; donde.isEnabled = !conversor.andando; bConvertir.isEnabled = n > 0; bConvertir.needsDisplay = true; bLimpiar.needsDisplay = true
        let hueco = conv ? conversor.trabajos.isEmpty : n == 0
        vacio.isHidden = plegada || !hueco
        vacio.stringValue = conv ? "Arrastrá acá tus WAV, FLAC, AIFF o ALAC, sueltos o en carpetas.\nCada .petal se compara con el original antes de guardarse." : "Arrastrá acá tu música, suelta o en carpetas.\nTambién lee FLAC, WAV, AIFF, ALAC, AAC y MP3."
    }
    @objc func quitar() {
        let s = tabla.seleccion; guard !s.isEmpty else { return }
        let fila = tabla.vista.selectedRowIndexes.first ?? 0; lista.quitar(s); cambioLista()
        if !tabla.visibles.isEmpty { tabla.vista.selectRowIndexes([min(fila, tabla.visibles.count-1)], byExtendingSelection: false) }
    }
    @objc func vaciar() { lista.quitar(IndexSet(lista.pistas.indices)); cambioLista() }
    @objc func sonarSeleccion() { if let i = tabla.seleccion.first { sonar(lista.pistas[i]) } }
    @objc func enFinder() { NSWorkspace.shared.activateFileViewerSelecting(tabla.seleccion.map { lista.pistas[$0].url }) }
    @objc func azar() { lista.azar.toggle(); memoria.set(lista.azar, forKey: "azar"); teclas(); estado() }
    @objc func repetir() { lista.repetir = Lista.Repetir(rawValue: (lista.repetir.rawValue + 1) % 3)!; memoria.set(lista.repetir.rawValue, forKey: "repetir"); teclas(); estado() }
    private func teclas() {
        bAzar.encendida = lista.azar; bRepetir.encendida = lista.repetir != .no
        bRepetir.poner(lista.repetir == .una ? "repeat.1" : "repeat", ["Repetir (R)", "Repite toda la lista (R)", "Repite esta obra (R)"][lista.repetir.rawValue])
    }
    @objc func plegar() {
        plegada.toggle(); bLista.encendida = !plegada; limites()
        var f = ventana.frame; let h = Control.equipo + (plegada ? 0 : max(200, altoLista)); f.origin.y += f.height - h; f.size.height = h
        ventana.setFrame(f, display: true, animate: false); acomodar()
    }
    private func modo(_ i: Int) { modos.elegida = i; graficos.modo = Graficos.Modo(rawValue: i) ?? .bandas; memoria.set(i, forKey: "modo") }
    @objc func elegirModo(_ s: NSMenuItem) { modo(s.tag) }
    @objc func elegirAspecto(_ s: NSMenuItem) { memoria.set(s.tag, forKey: "aspecto"); aspecto() }
    func aspecto() { NSApp.appearance = [nil, NSAppearance(named: .aqua), NSAppearance(named: .darkAqua)][memoria.integer(forKey: "aspecto")] }
    func controlTextDidChange(_ n: Notification) { tabla.filtro = buscar.stringValue }
    func control(_ c: NSControl, textView: NSTextView, doCommandBy s: Selector) -> Bool {
        if s == #selector(NSResponder.insertNewline(_:)), !tabla.visibles.isEmpty { let p = lista.pistas[tabla.visibles[0]]; buscar.stringValue = ""; tabla.filtro = ""; ventana.makeFirstResponder(tabla.vista); sonar(p); return true }
        if s == #selector(NSResponder.cancelOperation(_:)) { buscar.stringValue = ""; tabla.filtro = ""; ventana.makeFirstResponder(tabla.vista); return true }
        return false
    }
    @objc func irABuscar() { if plegada { plegar() }; secciones.elegida = 0; acomodar(); ventana.makeFirstResponder(buscar) }

    // MARK: Archivos y conversión
    @objc func agregar() {
        let p = NSOpenPanel(); p.canChooseDirectories = true; p.allowsMultipleSelection = true; p.allowedContentTypes = [.audio, .folder] + ["petal", "flac", "m3u8", "m3u"].compactMap { UTType(filenameExtension: $0) }; p.prompt = "Agregar"
        p.beginSheetModal(for: ventana) { [weak self] r in if r == .OK { self?.recibir(p.urls) } }
    }
    @objc func guardarLista() {
        let p = NSSavePanel(); p.nameFieldStringValue = "Lista.m3u8"; p.allowedContentTypes = [UTType(filenameExtension: "m3u8")!]
        p.beginSheetModal(for: ventana) { [weak self] r in guard r == .OK, let u = p.url, let s = self else { return }; do { try s.lista.escribirM3U(u) } catch { s.avisar("No se pudo guardar la lista", error.localizedDescription) } }
    }
    private func avisar(_ t: String, _ d: String) { let a = NSAlert(); a.messageText = t; a.informativeText = d; a.beginSheetModal(for: ventana) }
    @objc func convertirSeleccion() {
        let s = tabla.seleccion, q = (s.isEmpty ? lista.pistas : s.map { lista.pistas[$0] })
        if plegada { plegar() }
        // Sin selección se toma toda la lista y se dejan afuera las que no corresponde convertir.
        conversor.agregar(q.filter { !s.isEmpty || (!$0.esPetal && extensionesConvertibles.contains($0.tipo)) }.map(\.url)); secciones.elegida = 1; acomodar()
    }
    @objc private func empezar() { if conversor.andando { conversor.cancelar() } else { conversor.empezar() } }
    @objc private func limpiar() { conversor.limpiar() }
    @objc private func elegirPerfil() { conversor.perfil = ["normal", "fuerte", "compacto"][max(0, perfil.indexOfSelectedItem)] }
    @objc private func elegirDonde() {
        guard donde.indexOfSelectedItem == donde.numberOfItems-1 else { if donde.indexOfSelectedItem == 0 { conversor.carpeta = nil }; return }
        let p = NSOpenPanel(); p.canChooseFiles = false; p.canChooseDirectories = true; p.canCreateDirectories = true; p.prompt = "Guardar acá"
        p.beginSheetModal(for: ventana) { [weak self] r in
            guard let s = self else { return }
            if r == .OK, let u = p.url { s.conversor.carpeta = u; if s.donde.numberOfItems == 3 { s.donde.removeItem(at: 1) }; s.donde.insertItem(withTitle: u.lastPathComponent, at: 1); s.donde.selectItem(at: 1) }
            else { s.donde.selectItem(at: s.conversor.carpeta == nil ? 0 : 1) }
        }
    }
    @objc private func verResultado() { let u = tablaC.vista.selectedRowIndexes.compactMap { conversor.trabajos[$0].destino }; if !u.isEmpty { NSWorkspace.shared.activateFileViewerSelecting(u) } }
    private func terminoConversion(_ t: [Trabajo]) {
        guard pasar.state == .on else { return }
        for j in t { if let d = j.destino {
            let n = Pista(d)
            // La que está puesta no se corta: el relevo espera a que se pase a otra.
            if let v = lista.pistas.first(where: { $0.url == j.url }) { relevos.append((v, n)) } else { lista.pistas.append(n) }
            lista.cargar(n)
        } }
        relevar(); lista.agregar([]); cambioLista()
    }
    private func relevar() {
        guard !relevos.isEmpty else { return }
        relevos.removeAll { v, n in
            if v === lista.actual { return false }
            if let i = lista.pistas.firstIndex(where: { $0 === v }) { lista.pistas[i] = n }
            return true
        }
        lista.agregar([]); lista.recordar(); tabla.rehacer()
    }
    @objc func exportar() {
        let q = tabla.seleccion.map { lista.pistas[$0] }.filter(\.esPetal); guard !q.isEmpty else { return }
        let p = NSOpenPanel(); p.canChooseFiles = false; p.canChooseDirectories = true; p.canCreateDirectories = true; p.prompt = "Exportar acá"
        p.beginSheetModal(for: ventana) { [weak self] r in
            guard r == .OK, let d = p.url else { return }
            DispatchQueue.global(qos: .userInitiated).async {
                var mal: [String] = [], bien: [URL] = []
                for x in q { do { bien.append(try exportarWav(x.url, d)) } catch { mal.append("\(x.titulo): \(error.localizedDescription)") } }
                DispatchQueue.main.async { if !bien.isEmpty { NSWorkspace.shared.activateFileViewerSelecting(bien) }; if !mal.isEmpty { self?.avisar("No se pudo exportar todo", mal.joined(separator: "\n")) } }
            }
        }
    }

    // MARK: Teclado y mandos del sistema
    /// Las letras son las de siempre en Winamp: Z X C V B, S, R, J, L.
    private func tecla(_ e: NSEvent) -> Bool {
        guard e.window === ventana, ventana.attachedSheet == nil, !(ventana.firstResponder is NSText), e.modifierFlags.intersection([.command, .control, .option]).isEmpty else { return false }
        switch e.keyCode { case 123: correr(-5); return true; case 124: correr(5); return true; case 49: alternar(); return true; default: break }
        switch e.charactersIgnoringModifiers?.lowercased() {
        case "z": anterior(); case "x": if motor.sonando { saltar(0) } else { alternar() }; case "c": alternar(); case "v": detener(); case "b": siguiente()
        case "s": azar(); case "r": repetir(); case "j": irABuscar(); case "l": agregar()
        case "1", "2", "3", "4": modo(Int(e.charactersIgnoringModifiers!)! - 1)
        default: return false
        }
        return true
    }
    private func mandos() {
        let c = MPRemoteCommandCenter.shared()
        c.playCommand.addTarget { [weak self] _ in if self?.motor.sonando == false { self?.alternar() }; return .success }
        c.pauseCommand.addTarget { [weak self] _ in if self?.motor.sonando == true { self?.alternar() }; return .success }
        c.togglePlayPauseCommand.addTarget { [weak self] _ in self?.alternar(); return .success }
        c.nextTrackCommand.addTarget { [weak self] _ in self?.siguiente(); return .success }
        c.previousTrackCommand.addTarget { [weak self] _ in self?.anterior(); return .success }
        c.changePlaybackPositionCommand.addTarget { [weak self] e in
            guard let s = self, let q = e as? MPChangePlaybackPositionCommandEvent, let a = s.lista.actual, a.duracion > 0 else { return .commandFailed }
            s.saltar(q.positionTime/a.duracion); return .success
        }
    }
    private func ahora() {
        let c = MPNowPlayingInfoCenter.default()
        guard let a = lista.actual else { c.nowPlayingInfo = nil; c.playbackState = .stopped; return }
        var d: [String: Any] = [MPMediaItemPropertyTitle: a.titulo, MPMediaItemPropertyArtist: a.artista, MPMediaItemPropertyAlbumTitle: a.album, MPMediaItemPropertyPlaybackDuration: a.duracion,
            MPNowPlayingInfoPropertyElapsedPlaybackTime: Double(motor.lugar()?.par ?? 0)/max(1, a.hz), MPNowPlayingInfoPropertyPlaybackRate: motor.sonando ? 1.0 : 0.0]
        if let t = tapa { d[MPMediaItemPropertyArtwork] = MPMediaItemArtwork(boundsSize: t.size) { _ in t } }
        c.nowPlayingInfo = d; c.playbackState = motor.sonando ? .playing : .paused
    }
    func validateMenuItem(_ m: NSMenuItem) -> Bool { validar(m.action, m) }
    func validateUserInterfaceItem(_ i: NSValidatedUserInterfaceItem) -> Bool { validar(i.action, nil) }
    private func validar(_ a: Selector?, _ m: NSMenuItem?) -> Bool {
        let s = tabla.seleccion
        switch a {
        case #selector(alternar): m?.title = motor.sonando ? "Pausar" : "Reproducir"
        case #selector(exportar): return s.contains { lista.pistas[$0].esPetal }
        case #selector(quitar), #selector(sonarSeleccion), #selector(enFinder): return !s.isEmpty && secciones.elegida == 0
        case #selector(convertirSeleccion), #selector(vaciar), #selector(guardarLista): return !lista.pistas.isEmpty
        case #selector(azar): m?.state = lista.azar ? .on : .off
        case #selector(repetir): m?.state = [.off, .on, .mixed][lista.repetir.rawValue]
        case #selector(plegar): m?.title = plegada ? "Mostrar la lista" : "Ocultar la lista"
        case #selector(elegirModo(_:)): m?.state = m?.tag == modos.elegida ? .on : .off
        case #selector(elegirAspecto(_:)): m?.state = m?.tag == memoria.integer(forKey: "aspecto") ? .on : .off
        default: break
        }
        return true
    }
}

func exportarWav(_ u: URL, _ carpeta: URL) throws -> URL {
    let d = FileManager.default.temporaryDirectory.appendingPathComponent("junco-\(UUID().uuidString)"); try FileManager.default.createDirectory(at: d, withIntermediateDirectories: true); defer { try? FileManager.default.removeItem(at: d) }
    let w = d.appendingPathComponent("s.wav"); try Proceso().correr(["leer", u.path, w.path])
    return try publicar(w, en: carpeta, nombre: u.deletingPathExtension().lastPathComponent, ext: "wav")
}

extension Control {
    /// Para revisar la interfaz sin tocar la pantalla: carga archivos en silencio, espera y guarda la ventana como PNG.
    func retratar(_ u: [URL], modo m: Int, seccion: Int, a salida: URL, en s: Double) {
        modos.elegida = m; graficos.modo = Graficos.Modo(rawValue: m) ?? .bandas; ventana.makeFirstResponder(nil)
        NSApp.appearance = NSAppearance(named: seccion >= 10 ? .aqua : .darkAqua); let seccion = seccion % 10
        if !u.isEmpty { sumar(u, en: nil, sonar: true) }
        if seccion == 1 { convertirSeleccion() }
        if seccion == 2 { plegar() }
        if seccion == 3 { conversor.agregar(Lista.expandir(u)); secciones.elegida = 1; conversor.empezar() }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.8) { self.saltar(0.42); self.motor.volumen = 0 }
        DispatchQueue.main.asyncAfter(deadline: .now() + s) {
            let v = self.ventana.contentView!.superview!, b = v.bitmapImageRepForCachingDisplay(in: v.bounds)!
            v.cacheDisplay(in: v.bounds, to: b)
            try? b.representation(using: .png, properties: [:])!.write(to: salida); exit(0)
        }
    }
}
