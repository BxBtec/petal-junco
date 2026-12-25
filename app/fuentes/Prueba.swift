// `Junco --autoprueba`: maneja la app con señales fabricadas y volumen cero. La corre `make probar-app`.
import AppKit

final class Prueba {
    private let c: Control, dir: URL
    private var fallas = 0
    init(_ c: Control) { self.c = c; dir = FileManager.default.temporaryDirectory.appendingPathComponent("junco-prueba-\(UUID().uuidString)") }
    private func ver(_ q: Bool, _ t: String) { print((q ? "bien   " : "FALLA  ") + t); if !q { fallas += 1 } }
    private func esperar(_ s: Double, _ q: () -> Bool = { false }) -> Bool {
        let fin = Date().addingTimeInterval(s)
        while Date() < fin { if q() { return true }; RunLoop.main.run(until: Date().addingTimeInterval(0.01)) }
        return q()
    }
    @discardableResult private func onda(_ n: String, hz: Int, canales: Int = 2, bits: Int = 16, segundos: Double) -> URL {
        let u = dir.appendingPathComponent(n), k = Int(segundos*Double(hz)), paso = canales*bits/8; var d = Data()
        func p(_ v: Int, _ b: Int) { for j in 0..<b { d.append(UInt8(truncatingIfNeeded: v >> (8*j))) } }
        d.append(Data("RIFF".utf8)); p(36+k*paso, 4); d.append(Data("WAVEfmt ".utf8)); p(16, 4); p(1, 2); p(canales, 2); p(hz, 4); p(hz*paso, 4); p(paso, 2); p(bits, 2); d.append(Data("data".utf8)); p(k*paso, 4)
        let a = Double(1 << (bits-1))*0.4
        for i in 0..<k { for q in 0..<canales { p(Int(a*sin(2 * .pi*Double(440*(q+1))*Double(i)/Double(hz))), bits/8) } }
        try! d.write(to: u); return u
    }
    private func fila(_ u: URL) -> Pista? { c.lista.pistas.first { $0.url.path == u.path } }

    func correr() {
        try! FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        setlinebuf(stdout); c.lista.recuerda = false; c.motor.volumen = 0; c.lista.azar = false; c.lista.repetir = .no
        let a = onda("a.wav", hz: 44100, segundos: 1.5), b = onda("b.wav", hz: 44100, bits: 24, segundos: 1.5), d = onda("d.wav", hz: 48000, bits: 24, segundos: 1.5), m = onda("mono.wav", hz: 44100, canales: 1, segundos: 1)
        c.sumar([a, b, d], en: nil, sonar: true)
        ver(esperar(3) { self.c.lista.pistas.allSatisfy(\.cargada) } && fila(b)?.bits == 24 && abs(fila(a)!.duracion - 1.5) < 1e-6, "lee formato y duración")
        ver(esperar(4) { self.c.lista.actual === self.fila(b) }, "pasa sola a la segunda")
        ver(c.motor.costuras.contains { $0.0 === self.fila(b) && $0.1 == 66150 }, "sin un solo par de más o de menos entre obras")
        let mil = Vivo.centros.enumerated().min { abs($0.1-440) < abs($1.1-440) }!.0
        _ = esperar(0.4); let v = c.graficos.vivo
        ver(v.bandas[mil] > -14 && v.bandas[mil] < -8 && v.bandas[5] < -50, "la barra de 440 Hz mide \(v.bandas[mil]) dB (esperado: −11)")
        ver(esperar(4) { self.c.lista.actual === self.fila(d) } && esperar(1) { (self.c.motor.lugar()?.par ?? 0) > 4800 }, "sigue al cambiar de 44,1 a 48 kHz")
        ver(esperar(4) { !self.c.motor.sonando }, "se detiene al final de la lista")
        c.sonar(fila(a)!); _ = esperar(0.5); c.alternar(); let p0 = c.motor.lugar()!.par; _ = esperar(0.3)
        ver(!c.motor.sonando && c.motor.lugar()!.par == p0 && p0 > 8000, "la pausa conserva el lugar")
        c.saltar(0.5); ver(abs(c.motor.lugar()!.par - 33075) < 2, "salta en pausa"); c.alternar(); _ = esperar(0.3); ver(c.motor.lugar()!.par > 33075, "sigue desde el salto")
        c.lista.repetir = .una; c.sonar(fila(b)!); ver(esperar(4) { self.c.motor.costuras.filter { $0.0 === self.fila(b) }.count == 2 } && c.lista.actual === fila(b), "repite una obra"); c.lista.repetir = .no
        c.siguiente(); ver(c.lista.actual === fila(d), "siguiente"); c.detener()

        // Conversión: nombres ocupados, archivo que no corresponde y relevo en la lista.
        let ocupado = dir.appendingPathComponent("a.petal"); try! Data("no me pises".utf8).write(to: ocupado)
        c.sonar(fila(b)!); _ = esperar(0.1)
        c.conversor.agregar([a, b, d, m]); c.conversor.empezar()
        ver(esperar(20) { !self.c.conversor.andando }, "termina la conversión"); _ = esperar(0.2)
        let t = c.conversor.trabajos
        ver(t[0].destino?.lastPathComponent == "a 2.petal" && (try? Data(contentsOf: ocupado)) == Data("no me pises".utf8), "no pisa un archivo existente")
        ver(t[1].destino != nil && t[2].destino != nil && t[1].despues < t[1].antes, "convierte 24 bits a 44,1 y 48 kHz")
        if case .error(let e) = t[3].estado { ver(e.contains("estéreo"), "explica por qué no toma mono: \(e)") } else { ver(false, "mono") }
        ver(fila(a) == nil && fila(t[0].destino!) != nil, "el .petal reemplaza al original en la lista")
        ver(fila(b) != nil && c.lista.actual === fila(b), "la que suena no se corta")
        c.siguiente(); _ = esperar(0.2); ver(fila(b) == nil && fila(t[1].destino!) != nil, "y se releva al pasar a otra")
        ver(FileManager.default.fileExists(atPath: a.path), "los originales quedan")
        c.detener()
        if let x = try? exportarWav(t[1].destino!, dir) { ver((try? Data(contentsOf: x)) == (try? Data(contentsOf: b)), "vuelve a WAV idéntico") } else { ver(false, "exporta a WAV") }

        // Los dos formatos .petal suenan seguidos, sin huecos y con el mismo audio que el WAV.
        do {
            let (u, _) = try convertir(a, a: dir, perfil: "normal", proceso: Proceso()) { _ in }, (k, _) = try convertir(b, a: dir, perfil: "compacto", proceso: Proceso()) { _ in }
            ver(try LectorPetal(u).datos.formato == UInt32(JUNCO_UNIDADES) && LectorPetal(k).datos.formato == UInt32(JUNCO_COMPACTO), "distingue los dos formatos .petal")
            for (p, w) in [(u, a), (k, b)] {
                let x = try LectorPetal(p), y = try LectorMac(w), n = x.pares, cero = [Float](repeating: 9, count: n); var xi = cero, xd = cero, yi = cero, yd = cero
                try x.leer(0, n, &xi, &xd); try y.leer(0, n, &yi, &yd); ver(xi == yi && xd == yd && x.verificado, "\(p.lastPathComponent): el reproductor recibe el audio exacto")
            }
            c.lista.quitar(IndexSet(c.lista.pistas.indices)); c.sumar([u, k], en: nil, sonar: true)
            _ = esperar(0.8); ver(c.graficos.vivo.bandas[mil] > -14 && c.motor.lugar()!.par > 10000, "suena el formato por unidades")
            ver(esperar(4) { self.c.lista.actual === self.fila(k) } && c.motor.costuras.contains { $0.0 === self.fila(k) && $0.1 == 66150 }, "pasa de uno al otro sin un par de más ni de menos")
            _ = esperar(0.6); ver(c.graficos.vivo.bandas[mil] > -14, "suena el formato compacto"); c.detener()
            c.sumar(t.compactMap(\.destino), en: nil, sonar: false); _ = esperar(3) { self.c.lista.pistas.allSatisfy(\.cargada) }
        } catch { ver(false, "dos formatos: \(error.localizedDescription)") }

        // Etiquetas y lista.
        var e = Etiquetas(); e.campos = [("TITLE", "Ñandú № 3"), ("ARTIST", "Ana")]; e.tapa = Data([1, 2, 3])
        do { try etiquetar(t[2].destino!, e) } catch { ver(false, "\(error)") }
        let q = Etiquetas.leer(t[2].destino!); ver(q.primera("TITLE") == "Ñandú № 3" && q.tapa == Data([1, 2, 3]), "etiquetas y tapa")
        let l = dir.appendingPathComponent("l.m3u8"); try! c.lista.escribirM3U(l); ver(Lista.leerM3U(l).map(\.path) == c.lista.pistas.map(\.url.path), "guarda y abre la lista")
        c.lista.azar = true; var vistas = Set<ObjectIdentifier>(); c.lista.actual = c.lista.pistas[0]; c.lista.azar = false; c.lista.azar = true
        while let n = Optional(c.lista.actual!), vistas.insert(ObjectIdentifier(n)).inserted { if let s = c.lista.vecina(1, pedida: false) { c.lista.actual = s } }
        ver(vistas.count == c.lista.pistas.count, "al azar pasa una vez por cada obra"); c.lista.azar = false

        // Un archivo roto se saltea y se cancela a mitad de camino sin dejar restos.
        let roto = dir.appendingPathComponent("roto.petal"); var z = try! Data(contentsOf: t[1].destino!); z[z.count/2] ^= 255; try! z.write(to: roto)
        c.sumar([roto], en: 0, sonar: true); ver(esperar(4) { self.fila(roto)?.error != nil && self.c.lista.actual !== self.fila(roto) }, "saltea un archivo dañado: \(fila(roto)?.error ?? "")"); c.detener()
        let largo = onda("largo.wav", hz: 48000, bits: 24, segundos: 40); c.conversor.agregar([largo]); c.conversor.empezar(); _ = esperar(0.03); c.conversor.cancelar(); _ = esperar(5) { !self.c.conversor.andando }
        ver(!FileManager.default.fileExists(atPath: dir.appendingPathComponent("largo.petal").path), "cancelar no deja nada")
        ver(!(try! FileManager.default.contentsOfDirectory(atPath: dir.path)).contains { $0.hasPrefix(".junco") }, "sin archivos a medias")
        try? FileManager.default.removeItem(at: dir)
        print(fallas == 0 ? "La app pasó todas las pruebas." : "\(fallas) fallas."); exit(fallas == 0 ? 0 : 1)
    }
}
