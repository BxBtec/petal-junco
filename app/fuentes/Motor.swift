// Reproducción sin cortes entre obras de igual frecuencia. Una cola decodifica y programa; el hilo principal sólo pide.
import AVFoundation

final class Motor {
    struct Lugar { let pista: Pista; let par: Int; let linea: Int; let hz: Double }
    private struct Tramo { let linea: Int; let pista: Pista; let desde: Int; let hz: Double }

    var alTerminar: () -> Void = {}
    var alFallar: (Pista, String) -> Void = { _, _ in }
    private(set) var sonando = false

    private let motor = AVAudioEngine(), nodo = AVAudioPlayerNode()
    private let cola = DispatchQueue(label: "junco.audio", qos: .userInitiated)
    private let llave = NSLock()
    // Bajo llave.
    private var serie = 0, tramos: [Tramo] = [], _proxima: Pista?
    private var anclaPista: Pista?, anclaPar = 0
    // Sólo en la cola.
    private var fuente: Fuente?, pista: Pista?, cursor = 0, linea = 0, enCola = 0, esperaFormato: Pista?
    private var hz = 0.0, formato: AVAudioFormat?
    private let lote = 8192

    // Últimos segundos decodificados, por posición de la línea de tiempo. De acá salen los gráficos.
    static let memoria = 1 << 18
    private let histI = UnsafeMutablePointer<Float>.allocate(capacity: Motor.memoria), histD = UnsafeMutablePointer<Float>.allocate(capacity: Motor.memoria)
    private var histFin = 0

    init() {
        histI.initialize(repeating: 0, count: Motor.memoria); histD.initialize(repeating: 0, count: Motor.memoria)
        motor.attach(nodo)
        // Al enchufar auriculares o cambiar de salida macOS detiene el motor: se sigue desde el mismo punto.
        NotificationCenter.default.addObserver(forName: .AVAudioEngineConfigurationChange, object: motor, queue: .main) { [weak self] _ in
            guard let self, self.sonando, let l = self.lugar() else { return }
            self.reproducir(l.pista, par: l.par)
        }
    }

    var volumen: Float { get { motor.mainMixerNode.outputVolume } set { motor.mainMixerNode.outputVolume = newValue } }
    var proxima: Pista? {
        get { llave.withLock { _proxima } }
        set { llave.withLock { _proxima = newValue } }
    }

    func reproducir(_ p: Pista, par: Int = 0) {
        sonando = true
        let s = llave.withLock { () -> Int in serie += 1; tramos = []; anclaPista = p; anclaPar = par; return serie }
        cola.async { [self] in
            vaciar()
            guard vigente(s) else { return }
            abrir(p, par, s)
        }
    }
    func pausar() {
        guard sonando else { return }
        let l = lugar()
        sonando = false
        llave.withLock { serie += 1; tramos = []; if let l { anclaPista = l.pista; anclaPar = l.par } }
        cola.async { [self] in vaciar(); if !vigenteSonando() { motor.pause() } }
    }
    func seguir() { if let l = lugar() { reproducir(l.pista, par: l.par) } }
    func detener() { pausar(); llave.withLock { anclaPar = 0 } }
    func preparar(_ p: Pista?, par: Int = 0) { pausar(); llave.withLock { anclaPista = p; anclaPar = par } }
    func saltar(_ par: Int) {
        guard let l = lugar() else { return }
        let q = max(0, par)
        if sonando { reproducir(l.pista, par: q) } else { llave.withLock { anclaPista = l.pista; anclaPar = q } }
    }

    /// Qué se está oyendo ahora, descontando la demora de la salida.
    func lugar() -> Lugar? {
        var ahora = 0
        if sonando, let r = nodo.lastRenderTime, let t = nodo.playerTime(forNodeTime: r), t.isSampleTimeValid {
            ahora = max(0, Int(t.sampleTime) - Int(motor.outputNode.presentationLatency * t.sampleRate))
        }
        return llave.withLock {
            if let t = tramos.last(where: { $0.linea <= ahora }) ?? tramos.first {
                return Lugar(pista: t.pista, par: t.desde + max(0, ahora - t.linea), linea: ahora, hz: t.hz)
            }
            return anclaPista.map { Lugar(pista: $0, par: anclaPar, linea: -1, hz: 0) }
        }
    }
    /// Comienzos de cada obra en la línea de tiempo; la autoprueba controla con esto que no haya huecos.
    var costuras: [(Pista, Int)] { llave.withLock { tramos.map { ($0.pista, $0.linea) } } }
    /// Copia `n` pares que terminan cerca de lo que suena. Falso si todavía no están.
    func muestras(hasta fin: Int, _ n: Int, _ a: UnsafeMutablePointer<Float>, _ b: UnsafeMutablePointer<Float>) -> Bool {
        llave.withLock {
            guard fin <= histFin, fin > histFin - Motor.memoria + n else { return false }
            let nada = max(0, n - fin); var j = nada
            a.update(repeating: 0, count: nada); b.update(repeating: 0, count: nada)
            while j < n {
                let k = (fin - n + j) & (Motor.memoria-1), m = min(n - j, Motor.memoria - k)
                (a + j).update(from: histI + k, count: m); (b + j).update(from: histD + k, count: m); j += m
            }
            return true
        }
    }

    private func vigente(_ s: Int) -> Bool { llave.withLock { s == serie } }
    private func vigenteSonando() -> Bool { llave.withLock { !tramos.isEmpty } }

    private func vaciar() {
        nodo.stop()
        fuente = nil; pista = nil; esperaFormato = nil
        linea = 0; enCola = 0
        llave.withLock { histFin = 0 }
    }
    private func fallar(_ p: Pista, _ s: Int, _ e: Error) {
        DispatchQueue.main.async { [self] in
            guard vigente(s) else { return }
            sonando = false; alFallar(p, e.localizedDescription)
        }
    }
    private func abrir(_ p: Pista, _ par: Int, _ s: Int) {
        do {
            let f = try abrirFuente(p.url)
            if f.hz != hz || formato == nil {
                hz = f.hz; formato = AVAudioFormat(standardFormatWithSampleRate: hz, channels: 2)
                motor.connect(nodo, to: motor.mainMixerNode, format: formato)
            }
            fuente = f; pista = p; cursor = min(par, f.pares)
            if !motor.isRunning { try motor.start() }
            anotar(p)
            programar(s)
            if !nodo.isPlaying { nodo.play() }
        } catch { fallar(p, s, error) }
    }
    private func anotar(_ p: Pista) {
        let t = Tramo(linea: linea, pista: p, desde: cursor, hz: hz)
        llave.withLock { tramos.append(t); if tramos.count > 8 { tramos.removeFirst() } }
    }
    private func programar(_ s: Int) {
        let limite = max(4, Int((0.7 * hz / Double(lote)).rounded(.up)))
        while enCola < limite, vigente(s), let f = fuente, let p = pista {
            if cursor >= f.pares {
                let q = llave.withLock { () -> Pista? in defer { _proxima = nil }; return _proxima }
                fuente = nil; pista = nil
                guard let q else { break }
                do {
                    let g = try abrirFuente(q.url)
                    if g.hz != hz { esperaFormato = q; break }
                    fuente = g; pista = q; cursor = 0; anotar(q)
                } catch { esperaFormato = q; break } // el error se informa cuando le toque sonar
                continue
            }
            let n = min(lote, f.pares - cursor)
            guard let b = AVAudioPCMBuffer(pcmFormat: formato!, frameCapacity: AVAudioFrameCount(n)) else { return }
            b.frameLength = AVAudioFrameCount(n)
            let c = b.floatChannelData!
            do { try f.leer(cursor, n, c[0], c[1]) } catch { fallar(p, s, error); return }
            llave.withLock {
                for j in 0..<n { let k = (linea + j) & (Motor.memoria-1); histI[k] = c[0][j]; histD[k] = c[1][j] }
                histFin = linea + n
            }
            cursor += n; linea += n; enCola += 1
            nodo.scheduleBuffer(b, completionCallbackType: .dataPlayedBack) { [weak self] _ in
                self?.cola.async { self?.consumido(s) }
            }
        }
        if enCola == 0 { agotado(s) }
    }
    private func consumido(_ s: Int) {
        guard vigente(s) else { return }
        enCola -= 1
        programar(s)
    }
    private func agotado(_ s: Int) {
        guard vigente(s) else { return }
        if let q = esperaFormato {
            nodo.stop(); esperaFormato = nil; linea = 0; cursor = 0
            llave.withLock { tramos = []; histFin = 0; anclaPista = q; anclaPar = 0 }
            abrir(q, 0, s)
        } else {
            DispatchQueue.main.async { [self] in
                guard vigente(s) else { return }
                sonando = false
                if let l = llave.withLock({ tramos.last }) { llave.withLock { tramos = []; anclaPista = l.pista; anclaPar = 0 } }
                alTerminar()
            }
        }
    }
}
