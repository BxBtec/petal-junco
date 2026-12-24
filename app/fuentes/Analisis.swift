// Medidas para los gráficos. En vivo: bandas, curva, niveles y estéreo. De la obra entera: el surco y el mapa.
import Accelerate

/// Potencia por frecuencia con ventana de Hann. 0 dB es una senoidal a escala completa.
final class Espectro {
    let n: Int, plan: vDSP_DFT_Setup
    private var ventana: [Float], re: [Float], im: [Float], a: [Float], b: [Float]
    init(_ n: Int) {
        self.n = n; plan = vDSP_DFT_zrop_CreateSetup(nil, vDSP_Length(n), .FORWARD)!
        ventana = [Float](repeating: 0, count: n); vDSP_hann_window(&ventana, vDSP_Length(n), Int32(vDSP_HANN_DENORM))
        re = [Float](repeating: 0, count: n/2); im = re; a = re; b = re
    }
    deinit { vDSP_DFT_DestroySetup(plan) }
    func sumar(_ x: UnsafePointer<Float>, a salida: inout [Float]) {
        for i in 0..<n/2 { a[i] = x[2*i] * ventana[2*i]; b[i] = x[2*i+1] * ventana[2*i+1] }
        vDSP_DFT_Execute(plan, a, b, &re, &im)
        im[0] = 0
        // zrop devuelve el doble; la ventana de Hann promedia 1/2. Amplitud = |X| / (n/2).
        let k = 1 / (Float(n)/2 * Float(n)/2)
        for i in 0..<n/2 { salida[i] += (re[i]*re[i] + im[i]*im[i]) * k }
    }
}

/// Suma la potencia entre dos frecuencias, con fracciones de casillero. 1,5 es el ancho de ruido de Hann.
func energia(_ p: [Float], _ hzPorCasillero: Double, _ f0: Double, _ f1: Double) -> Float {
    let a = f0 / hzPorCasillero + 0.5, b = min(f1 / hzPorCasillero + 0.5, Double(p.count))
    guard b > a else { return 0 }
    var s = 0.0, i = Int(a)
    while Double(i) < b { s += Double(p[i]) * (min(b, Double(i+1)) - max(a, Double(i))); i += 1 }
    return Float(s / 1.5)
}
func db(_ p: Float) -> Float { p > 1e-12 ? 10 * log10(p) : -120 }

final class Vivo {
    static let centros: [Double] = (0..<31).map { 1000 * pow(10, Double($0 - 17) / 10) } // tercios de octava, 20 Hz a 20 kHz
    static let puntos = 180
    var bandas = [Float](repeating: -120, count: 31), topes = [Float](repeating: -120, count: 31)
    var curva = [Float](repeating: -120, count: Vivo.puntos), promedio = [Float](repeating: 0, count: Vivo.puntos), pesoPromedio: Float = 0
    var nivel: [Float] = [-120, -120], pico: [Float] = [-120, -120]
    var correlacion: Float = 0
    var traza: [(Float, Float)] = []
    private var espera = [Double](repeating: 0, count: 31), esperaPico = [0.0, 0.0]
    private let largo = Espectro(16384), corto = Espectro(4096)
    private let x = UnsafeMutablePointer<Float>.allocate(capacity: 16384), y = UnsafeMutablePointer<Float>.allocate(capacity: 16384)
    private var pl = [Float](repeating: 0, count: 8192), pc = [Float](repeating: 0, count: 2048)
    private var ultimaLinea = -1, ultimaPista: Pista?

    static func frecuencia(_ u: Double) -> Double { 20 * pow(1000, u) }

    /// Falso cuando ya no queda nada que mover.
    func avanzar(_ m: Motor, _ dt: Double) -> Bool {
        let l = m.lugar(), hz = l?.hz ?? 0
        if l?.pista !== ultimaPista { ultimaPista = l?.pista; promedio = [Float](repeating: 0, count: Vivo.puntos); pesoPromedio = 0 }
        var nuevas = [Float](repeating: -120, count: 31), fina = [Float](repeating: -120, count: Vivo.puntos), niv: [Float] = [-120, -120], pic = niv
        let hay = m.sonando && hz > 0 && l!.linea != ultimaLinea && l!.linea > 0
        // El centro de la ventana corta cae en lo que suena.
        if hay, m.muestras(hasta: l!.linea + 2048, 16384, x, y) {
            ultimaLinea = l!.linea
            for i in 0..<pl.count { pl[i] = 0 }; for i in 0..<pc.count { pc[i] = 0 }
            largo.sumar(x, a: &pl); largo.sumar(y, a: &pl); corto.sumar(x + 12288, a: &pc); corto.sumar(y + 12288, a: &pc)
            let hl = hz/16384, hc = hz/4096
            func banda(_ a: Double, _ b: Double) -> Float { a < 400 ? energia(pl, hl, a, b) : energia(pc, hc, a, b) }
            for i in 0..<31 where Vivo.centros[i] < hz/2 { nuevas[i] = db(banda(Vivo.centros[i]*0.8913, Vivo.centros[i]*1.122) / 2) }
            for i in 0..<Vivo.puntos {
                let f = Vivo.frecuencia((Double(i) + 0.5)/Double(Vivo.puntos)); guard f < hz/2 else { break }
                let e = banda(f*0.9439, f*1.0595) / 2 // sexto de octava
                fina[i] = db(e); promedio[i] += e
            }
            pesoPromedio += 1
            var xy: Float = 0, xx: Float = 0, yy: Float = 0; let ini = 16384 - 2048 - 1024
            vDSP_dotpr(x+ini, 1, y+ini, 1, &xy, 2048); vDSP_dotpr(x+ini, 1, x+ini, 1, &xx, 2048); vDSP_dotpr(y+ini, 1, y+ini, 1, &yy, 2048)
            niv = [db(2*xx/2048), db(2*yy/2048)]
            var a: Float = 0, b: Float = 0; vDSP_maxmgv(x+ini, 1, &a, 2048); vDSP_maxmgv(y+ini, 1, &b, 2048); pic = [db(a*a), db(b*b)]
            correlacion += (xy / max(1e-9, sqrt(xx*yy)) - correlacion) * 0.15
            traza = stride(from: 0, to: 2048, by: 2).map { (x[ini+$0], y[ini+$0]) }
        } else if m.sonando { return true }
        let cae = Float(dt * 32)
        var vivo = m.sonando
        for i in 0..<31 {
            bandas[i] = max(nuevas[i], bandas[i] - cae)
            if bandas[i] >= topes[i] { topes[i] = bandas[i]; espera[i] = 0.9 }
            else { espera[i] -= dt; if espera[i] < 0 { topes[i] = max(bandas[i], topes[i] - Float(dt*20)) } }
            if topes[i] > -70 { vivo = true }
        }
        for i in 0..<Vivo.puntos { curva[i] = max(fina[i], curva[i] - cae) }
        for c in 0..<2 {
            nivel[c] = max(niv[c], nivel[c] - cae)
            if pic[c] >= pico[c] { pico[c] = pic[c]; esperaPico[c] = 1.2 } else { esperaPico[c] -= dt; if esperaPico[c] < 0 { pico[c] = max(pic[c], pico[c] - Float(dt*20)) } }
        }
        if !m.sonando { traza = [] }
        return vivo
    }
}

/// La obra entera, medida una vez.
final class Obra {
    static let filas = 84
    let duracion: Double
    /// Energía por tramo corto, en décimas de escala: 0 silencio, 1 lo más fuerte.
    fileprivate(set) var surco: [Float] = []
    fileprivate(set) var mapa: [Float] = [], columnas = 0
    init(_ d: Double) { duracion = d }

    static func medir(_ url: URL, seguir: () -> Bool) throws -> Obra? {
        let f = try abrirFuente(url), o = Obra(Double(f.pares)/f.hz)
        let paso = max(32, Int(f.hz * 0.001), f.pares / 1_500_000 + 1), n = 16384
        let a = UnsafeMutablePointer<Float>.allocate(capacity: n), b = UnsafeMutablePointer<Float>.allocate(capacity: n); defer { a.deallocate(); b.deallocate() }
        o.surco.reserveCapacity(f.pares/paso + 1)
        o.columnas = max(1, min(728, f.pares / 4096))
        o.mapa = [Float](repeating: 0, count: o.columnas * filas)
        var peso = [Float](repeating: 0, count: o.columnas)
        let e = Espectro(4096); var p = [Float](repeating: 0, count: 2048), i = 0, resto: Float = 0, juntos = 0
        let bordes = (0...filas).map { Vivo.frecuencia(Double($0)/Double(filas)) }
        while i < f.pares {
            guard seguir() else { return nil }
            let m = min(n, f.pares - i); try f.leer(i, m, a, b)
            for j in 0..<m { resto += a[j]*a[j] + b[j]*b[j]; juntos += 1; if juntos == paso { o.surco.append(resto/Float(2*paso)); resto = 0; juntos = 0 } }
            var q = 0
            while q + 4096 <= m {
                let c = min(o.columnas - 1, Int(Double(i + q + 2048) / Double(f.pares) * Double(o.columnas)))
                for k in 0..<2048 { p[k] = 0 }
                e.sumar(a + q, a: &p); e.sumar(b + q, a: &p)
                for r in 0..<filas where bordes[r] < f.hz/2 { o.mapa[c*filas + r] += energia(p, f.hz/4096, bordes[r], max(bordes[r+1], bordes[r] + f.hz/4096)) / 2 }
                peso[c] += 1; q += 4096
            }
            i += m
        }
        if juntos > 0 || o.surco.isEmpty { o.surco.append(resto/Float(2*max(1, juntos))) }
        // Contraste según la propia obra: de lo más suave a lo más fuerte, con 20 dB de recorrido como mínimo.
        let orden = stride(from: 0, to: o.surco.count, by: max(1, o.surco.count/5000)).map { db(o.surco[$0]) }.sorted()
        let alto = orden[orden.count*98/100], bajo = min(alto - 20, max(alto - 50, orden[orden.count*8/100]))
        for j in o.surco.indices { o.surco[j] = max(0, min(1, (db(o.surco[j]) - bajo)/(alto - bajo))) }
        for c in 0..<o.columnas { for r in 0..<filas { let k = c*filas + r; o.mapa[k] = max(0, min(1, (db(o.mapa[k]/max(1, peso[c])) + 84) / 76)) } }
        return o
    }
}
