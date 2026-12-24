// Arranque, menús y órdenes de terminal: --convertir, --exportar, --autoprueba y --retrato (la ventana dibujada en un PNG).
import AppKit

final class App: NSObject, NSApplicationDelegate {
    var c: Control!
    var pendientes: [URL] = [], retrato: (salida: URL, modo: Int, seccion: Int, segundos: Double)?
    func applicationWillFinishLaunching(_ n: Notification) { c = Control(); c.aspecto(); menus() }
    func applicationDidFinishLaunching(_ n: Notification) {
        if retrato == nil {
            c.lista.agregar(Lista.leerM3U(Lista.archivo)); c.sumar([], en: nil, sonar: false)
            NSApp.activate(ignoringOtherApps: true)
        }
        c.ventana.makeKeyAndOrderFront(nil)
        if !pendientes.isEmpty { abrir(pendientes); pendientes = [] }
    }
    /// Desde Finder o el Dock: se agrega a la lista y suena.
    private func abrir(_ u: [URL]) {
        // Si ya está en la lista no se duplica.
        if u.count == 1, let p = c.lista.pistas.first(where: { $0.url.path == u[0].path }) { c.sonar(p); return }
        c.sumar(u, en: nil, sonar: true)
    }
    func application(_ a: NSApplication, open u: [URL]) { if a.isRunning && c?.ventana.isVisible == true { abrir(u) } else { pendientes += u } }
    func applicationShouldHandleReopen(_ a: NSApplication, hasVisibleWindows v: Bool) -> Bool { c.ventana.makeKeyAndOrderFront(nil); return true }
    func applicationShouldTerminate(_ a: NSApplication) -> NSApplication.TerminateReply {
        if c.conversor.andando {
            let q = NSAlert(); q.messageText = "Hay una conversión en marcha"; q.informativeText = "Si salís ahora, los archivos que faltan no se convierten. Los originales no se tocan."; q.addButton(withTitle: "Seguir convirtiendo"); q.addButton(withTitle: "Salir")
            if q.runModal() == .alertFirstButtonReturn { return .terminateCancel }
            c.conversor.cancelar()
        }
        if retrato == nil { c.lista.recordar() }
        return .terminateNow
    }
    func applicationSupportsSecureRestorableState(_ a: NSApplication) -> Bool { true }

    private func menus() {
        let barra = NSMenu(); NSApp.mainMenu = barra
        func menu(_ t: String, _ f: (NSMenu) -> Void) -> NSMenu { let i = NSMenuItem(), m = NSMenu(title: t); i.submenu = m; barra.addItem(i); f(m); return m }
        func item(_ m: NSMenu, _ t: String, _ a: Selector?, _ k: String = "", _ mod: NSEvent.ModifierFlags = .command, _ obj: AnyObject? = nil, _ tag: Int = 0) { let i = m.addItem(withTitle: t, action: a, keyEquivalent: k); i.keyEquivalentModifierMask = mod; i.target = obj; i.tag = tag }
        _ = menu("Junco") { m in
            item(m, "Acerca de Junco", #selector(NSApplication.orderFrontStandardAboutPanel(_:))); m.addItem(.separator())
            item(m, "Ocultar Junco", #selector(NSApplication.hide(_:)), "h"); item(m, "Ocultar los demás", #selector(NSApplication.hideOtherApplications(_:)), "h", [.command, .option]); m.addItem(.separator())
            item(m, "Salir de Junco", #selector(NSApplication.terminate(_:)), "q")
        }
        _ = menu("Archivo") { m in
            item(m, "Agregar…", #selector(Control.agregar), "o", .command, c); item(m, "Guardar lista…", #selector(Control.guardarLista), "s", .command, c); m.addItem(.separator())
            item(m, "Convertir a .petal", #selector(Control.convertirSeleccion), "k", .command, c); item(m, "Exportar a WAV…", #selector(Control.exportar), "e", .command, c); item(m, "Mostrar en Finder", #selector(Control.enFinder), "r", .command, c); m.addItem(.separator())
            item(m, "Vaciar la lista", #selector(Control.vaciar), "", .command, c); item(m, "Cerrar", #selector(NSWindow.performClose(_:)), "w")
        }
        _ = menu("Edición") { m in
            item(m, "Cortar", #selector(NSText.cut(_:)), "x"); item(m, "Copiar", #selector(NSText.copy(_:)), "c"); item(m, "Pegar", #selector(NSText.paste(_:)), "v"); item(m, "Seleccionar todo", #selector(NSText.selectAll(_:)), "a"); m.addItem(.separator())
            item(m, "Buscar en la lista", #selector(Control.irABuscar), "f", .command, c)
        }
        _ = menu("Reproducción") { m in
            item(m, "Reproducir", #selector(Control.alternar), "", .command, c); item(m, "Detener", #selector(Control.detener), ".", .command, c); item(m, "Siguiente", #selector(Control.siguiente), String(UnicodeScalar(NSRightArrowFunctionKey)!), .command, c); item(m, "Anterior", #selector(Control.anterior), String(UnicodeScalar(NSLeftArrowFunctionKey)!), .command, c); m.addItem(.separator())
            item(m, "Al azar", #selector(Control.azar), "", .command, c); item(m, "Repetir", #selector(Control.repetir), "", .command, c)
        }
        _ = menu("Ver") { m in
            for (i, t) in ["Bandas", "Curva", "Mapa", "Estéreo"].enumerated() { item(m, t, #selector(Control.elegirModo(_:)), "\(i+1)", .command, c, i) }
            m.addItem(.separator()); for (i, t) in ["Frente según el sistema", "Frente de aluminio", "Frente negro"].enumerated() { item(m, t, #selector(Control.elegirAspecto(_:)), "", .command, c, i) }
            m.addItem(.separator()); item(m, "Ocultar la lista", #selector(Control.plegar), "l", .command, c)
        }
        NSApp.windowsMenu = menu("Ventana") { m in item(m, "Minimizar", #selector(NSWindow.performMiniaturize(_:)), "m") }
    }
}

let args = Array(CommandLine.arguments.dropFirst())
func terminar(_ o: [String: Any], _ k: Int32) -> Never { print(String(decoding: try! JSONSerialization.data(withJSONObject: o, options: [.sortedKeys, .withoutEscapingSlashes]), as: UTF8.self)); exit(k) }
if args.count >= 3, args[0] == "--convertir" || args[0] == "--exportar" {
    do {
        let u = URL(fileURLWithPath: args[1]), d = URL(fileURLWithPath: args[2])
        if args[0] == "--exportar" { terminar(["archivo": try exportarWav(u, d).path], 0) }
        let (r, pcm) = try convertir(u, a: d, perfil: args.count > 3 ? args[3] : "normal", proceso: Proceso()) { _ in }
        terminar(["archivo": r.path, "bytes_pcm": pcm, "bytes_petal": (try r.resourceValues(forKeys: [.fileSizeKey])).fileSize ?? 0, "pcm_exacto": true], 0)
    } catch { terminar(["error": error.localizedDescription], 1) }
}
let app = NSApplication.shared, delegado = App()
if args.first == "--autoprueba" { delegado.retrato = (URL(fileURLWithPath: "/dev/null"), 0, 0, 0); Timer.scheduledTimer(withTimeInterval: 0.5, repeats: false) { _ in Prueba(delegado.c).correr() } }
app.setActivationPolicy(.regular); app.delegate = delegado
if args.count >= 5, args[0] == "--retrato" { // salida.png modo seccion segundos archivos…
    delegado.retrato = (URL(fileURLWithPath: args[1]), Int(args[2])!, Int(args[3])!, Double(args[4])!)
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) {
        let c = delegado.c!, r = delegado.retrato!, u = args.dropFirst(5).map { URL(fileURLWithPath: $0) }
        c.motor.volumen = 0; c.lista.recuerda = false; c.retratar(u, modo: r.modo, seccion: r.seccion, a: r.salida, en: r.segundos)
    }
}
app.run()
