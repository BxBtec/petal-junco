// Conversión a .petal. Nada se publica sin haber comparado cada muestra con el original, y el original no se toca.
import AudioToolbox
import CryptoKit
import Foundation

final class Trabajo {
    enum Estado { case espera, andando(String), listo, error(String) }
    let url: URL, nombre: String
    var estado = Estado.espera
    var antes: Int64 = 0, despues: Int64 = 0, pcm: Int64 = 0, destino: URL?, segundos = 0.0
    init(_ u: URL) { url = u; nombre = u.lastPathComponent; antes = Int64((try? u.resourceValues(forKeys: [.fileSizeKey]).fileSize) ?? 0) }
}

/// Un proceso `junco` que se puede cortar desde otro hilo.
final class Proceso {
    private let llave = NSLock(); private var p: Process?, cortado = false
    func cortar() { llave.withLock { cortado = true; p?.terminate() } }
    var cancelado: Bool { llave.withLock { cortado } }
    static var programa: URL {
        Bundle.main.executableURL!.deletingLastPathComponent().appendingPathComponent("junco-cli")
    }
    func correr(_ args: [String]) throws {
        let q = Process(), tubo = Pipe()
        q.executableURL = Proceso.programa; q.arguments = args; q.environment = [:]; q.standardError = tubo; q.standardOutput = FileHandle.nullDevice
        try llave.withLock { if cortado { throw ErrorJunco("Cancelado") }; try q.run(); p = q }
        let e = tubo.fileHandleForReading.readDataToEndOfFile()
        q.waitUntilExit(); llave.withLock { p = nil }
        if cancelado { throw ErrorJunco("Cancelado") }
        guard q.terminationStatus == 0 else {
            let t = String(decoding: e, as: UTF8.self).trimmingCharacters(in: .whitespacesAndNewlines)
            throw ErrorJunco(t.isEmpty ? "El compresor se cerró de golpe." : t.replacingOccurrences(of: "PETAL · ", with: ""))
        }
    }
}

/// Nombre libre en la carpeta: «tema.petal», «tema 2.petal»… Publica sin pisar nada, aunque otro lo cree en el medio.
func publicar(_ tmp: URL, en carpeta: URL, nombre: String, ext: String) throws -> URL {
    let puente = carpeta.appendingPathComponent(".junco-\(UUID().uuidString)")
    do { try FileManager.default.copyItem(at: tmp, to: puente) } catch { throw ErrorJunco("No se pudo guardar en «\(carpeta.lastPathComponent)». Revisá el espacio y los permisos.") }
    for k in 1...999 {
        let d = carpeta.appendingPathComponent(k == 1 ? "\(nombre).\(ext)" : "\(nombre) \(k).\(ext)")
        if renamex_np(puente.path, d.path, UInt32(RENAME_EXCL)) == 0 { return d }
        if errno != EEXIST { break }
    }
    try? FileManager.default.removeItem(at: puente)
    throw ErrorJunco("No se pudo guardar en «\(carpeta.lastPathComponent)».")
}

/// Convierte un archivo. Devuelve el destino y los bytes del PCM.
func convertir(_ src: URL, a carpeta: URL, perfil: String, proceso: Proceso, aviso: (String) -> Void) throws -> (URL, Int64) {
    let fm = FileManager.default
    let dir = fm.temporaryDirectory.appendingPathComponent("junco-\(UUID().uuidString)")
    try fm.createDirectory(at: dir, withIntermediateDirectories: true, attributes: [.posixPermissions: 0o700])
    defer { try? fm.removeItem(at: dir) }
    let wav = dir.appendingPathComponent("e.wav"), petal = dir.appendingPathComponent("s.petal")
    aviso("leyendo")
    let (n, paso) = try aWav(src, wav, proceso)
    aviso("comprimiendo")
    try proceso.correr([perfil, wav.path, petal.path])
    aviso("verificando")
    try autoreleasepool {
        let l = try LectorPetal(petal)
        guard l.pares == n, l.bits == paso*4 else { throw ErrorJunco("El archivo comprimido no coincide con el original.") }
        let f = try FileHandle(forReadingFrom: wav); defer { try? f.close() }
        try f.seek(toOffset: 44)
        var b = [UInt8](repeating: 0, count: 65536*paso), i = 0
        while i < n {
            if proceso.cancelado { throw ErrorJunco("Cancelado") }
            let m = min(65536, n - i)
            try b.withUnsafeMutableBytes { try l.leerPCM(i, m, $0.baseAddress!) }
            guard let r = try f.read(upToCount: m*paso), r.count == m*paso, b.withUnsafeBytes({ q in r.withUnsafeBytes { memcmp(q.baseAddress!, $0.baseAddress!, m*paso) } }) == 0
            else { throw ErrorJunco("El audio recuperado no es idéntico. No se guardó nada.") }
            i += m
        }
        guard l.verificado else { throw ErrorJunco("Falló el control de integridad.") }
    }
    try etiquetar(petal, Etiquetas.leer(src))
    return (try publicar(petal, en: carpeta, nombre: src.deletingPathExtension().lastPathComponent, ext: "petal"), Int64(n*paso))
}

func etiquetar(_ url: URL, _ e: Etiquetas) throws {
    var valores = e.campos.filter { c in !c.clave.isEmpty && c.clave != "COVER" && c.clave.utf8.allSatisfy { $0 >= 0x20 && $0 <= 0x7d && $0 != 0x3d } }
        .map { ($0.clave.uppercased(), Data($0.valor.utf8)) }
    // El bloque admite 16 MiB; una tapa que no entra se omite.
    let usado = valores.reduce(0) { $0 + $1.1.count + $1.0.utf8.count + 6 }
    guard usado < 1 << 20 else { throw ErrorJunco("Las etiquetas ocupan más de 1 MiB.") }
    if let t = e.tapa, t.count + usado + 32 < 16 << 20 { valores.append(("COVER", t)) }
    guard !valores.isEmpty else { return }
    let claves = valores.map { strdup($0.0)! }, datos = valores.map { v -> UnsafeMutablePointer<UInt8> in
        let p = UnsafeMutablePointer<UInt8>.allocate(capacity: max(1, v.1.count)); v.1.copyBytes(to: p, count: v.1.count); return p
    }
    defer { claves.forEach { free($0) }; datos.forEach { $0.deallocate() } }
    let campos = valores.indices.map { junco_campo(clave: claves[$0], valor: datos[$0], largo: valores[$0].1.count) }
    var err = [CChar](repeating: 0, count: Int(JUNCO_ERROR))
    guard junco_etiquetar(url.path, campos, campos.count, &err) != 0 else { throw ErrorJunco(String(cString: err)) }
}

/// Deja el PCM entero en un WAV canónico. En FLAC además controla el MD5 que guardó quien lo comprimió.
private func aWav(_ src: URL, _ wav: URL, _ proceso: Proceso) throws -> (Int, Int) {
    var ref: ExtAudioFileRef?
    guard ExtAudioFileOpenURL(src as CFURL, &ref) == noErr, let ref else { throw ErrorJunco("macOS no puede leer este archivo.") }
    defer { ExtAudioFileDispose(ref) }
    var d = AudioStreamBasicDescription(), t = UInt32(MemoryLayout.size(ofValue: d)), largo: Int64 = 0
    guard ExtAudioFileGetProperty(ref, kExtAudioFileProperty_FileDataFormat, &t, &d) == noErr else { throw ErrorJunco("No se reconoce el formato.") }
    t = 8; guard ExtAudioFileGetProperty(ref, kExtAudioFileProperty_FileLengthFrames, &t, &largo) == noErr else { throw ErrorJunco("No se conoce la duración.") }
    let bits = profundidad(d, src)
    guard [kAudioFormatLinearPCM, kAudioFormatAppleLossless, kAudioFormatFLAC].contains(d.mFormatID) else { throw ErrorJunco("Ya tiene pérdida; sólo se agrandaría.") }
    guard d.mChannelsPerFrame == 2 else { throw ErrorJunco(d.mChannelsPerFrame == 1 ? "Es mono; Junco guarda sólo estéreo." : "Tiene \(d.mChannelsPerFrame) canales; Junco guarda estéreo.") }
    guard bits == 16 || bits == 24 else { throw ErrorJunco(bits == 0 ? "Está en coma flotante; van 16 o 24 bits." : "Tiene \(bits) bits; Junco guarda 16 o 24.") }
    let paso = bits/4, hz = d.mSampleRate
    guard hz >= 8000, hz <= 384000, hz == hz.rounded() else { throw ErrorJunco("Frecuencia de muestreo fuera de rango.") }
    guard largo > 0, largo <= Int64((UInt32.max - 36)/6) else { throw ErrorJunco("La duración está fuera de rango.") }
    var pcm = AudioStreamBasicDescription(mSampleRate: hz, mFormatID: kAudioFormatLinearPCM, mFormatFlags: kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked,
        mBytesPerPacket: UInt32(paso), mFramesPerPacket: 1, mBytesPerFrame: UInt32(paso), mChannelsPerFrame: 2, mBitsPerChannel: UInt32(bits), mReserved: 0)
    guard ExtAudioFileSetProperty(ref, kExtAudioFileProperty_ClientDataFormat, UInt32(MemoryLayout.size(ofValue: pcm)), &pcm) == noErr else { throw ErrorJunco("No se pudo leer sin convertir.") }
    let total = UInt32(largo) * UInt32(paso)
    var cab = Data(); func u(_ v: UInt32) { withUnsafeBytes(of: v.littleEndian) { cab.append(contentsOf: $0) } }
    u(0x46464952); u(36 + total); u(0x45564157); u(0x20746d66); u(16); u(0x00020001); u(UInt32(hz)); u(UInt32(hz)*UInt32(paso)); u(UInt32(bits) << 16 | UInt32(paso)); u(0x61746164); u(total)
    guard FileManager.default.createFile(atPath: wav.path, contents: cab) else { throw ErrorJunco("No hay lugar para trabajar.") }
    let f = try FileHandle(forWritingTo: wav); defer { try? f.close() }
    try f.seekToEnd()
    let info = d.mFormatID == kAudioFormatFLAC ? InfoFlac(src) : nil
    var md5 = Insecure.MD5(), n: Int64 = 0
    let cap = 65536*paso, mem = UnsafeMutableRawPointer.allocate(byteCount: cap, alignment: 16); defer { mem.deallocate() }
    while true {
        if proceso.cancelado { throw ErrorJunco("Cancelado") }
        var m: UInt32 = 65536
        var l = AudioBufferList(mNumberBuffers: 1, mBuffers: AudioBuffer(mNumberChannels: 2, mDataByteSize: UInt32(cap), mData: mem))
        guard ExtAudioFileRead(ref, &m, &l) == noErr else { throw ErrorJunco("El original está dañado.") }
        if m == 0 { break }
        n += Int64(m); guard n <= largo else { throw ErrorJunco("El original dura más de lo que anuncia.") }
        let b = UnsafeRawBufferPointer(start: mem, count: Int(m)*paso)
        if info != nil { md5.update(bufferPointer: b) }
        try f.write(contentsOf: b)
    }
    guard n == largo else { throw ErrorJunco("El original está incompleto.") }
    if let info, info.md5.contains(where: { $0 != 0 }), Data(md5.finalize()) != info.md5 { throw ErrorJunco("El FLAC original está dañado: no coincide su MD5.") }
    return (Int(n), paso)
}

final class Conversor {
    private(set) var trabajos: [Trabajo] = []
    var carpeta: URL? // nil: junto a cada original
    var perfil = "normal"
    var alCambiar: () -> Void = {}
    var alTerminar: ([Trabajo]) -> Void = { _ in }
    private var procesos: [Proceso] = [], tanda = 0
    private(set) var andando = false
    private let cola: OperationQueue = { let q = OperationQueue(); q.maxConcurrentOperationCount = max(1, min(6, ProcessInfo.processInfo.activeProcessorCount/2)); q.qualityOfService = .userInitiated; return q }()

    func agregar(_ urls: [URL]) {
        let ya = Set(trabajos.map(\.url))
        for u in urls where !ya.contains(u) {
            let t = Trabajo(u)
            if u.pathExtension.lowercased() == "petal" { t.estado = .error("Ya es .petal.") }
            else if !extensionesConvertibles.contains(u.pathExtension.lowercased()) { t.estado = .error("Ya tiene pérdida; sólo se agrandaría.") }
            trabajos.append(t)
        }
        alCambiar()
    }
    var pendientes: Int { trabajos.filter { if case .espera = $0.estado { return true }; return false }.count }
    func limpiar() { guard !andando else { return }; trabajos = []; alCambiar() }
    func quitar(_ i: IndexSet) { guard !andando else { return }; for k in i.reversed() where k < trabajos.count { trabajos.remove(at: k) }; alCambiar() }
    func cancelar() { procesos.forEach { $0.cortar() } }
    func empezar() {
        let lista = trabajos.filter { if case .espera = $0.estado { return true }; return false }
        guard !andando, !lista.isEmpty else { return }
        andando = true; procesos = []
        let perfil = perfil, carpeta = carpeta, grupo = DispatchGroup()
        for t in lista {
            let p = Proceso(); procesos.append(p); grupo.enter()
            cola.addOperation { [weak self] in
                defer { grupo.leave() }
                func poner(_ e: Trabajo.Estado, _ f: @escaping () -> Void = {}) { DispatchQueue.main.async { t.estado = e; f(); self?.alCambiar() } }
                if p.cancelado { poner(.espera); return }
                let t0 = Date()
                do {
                    let (d, pcm) = try convertir(t.url, a: carpeta ?? t.url.deletingLastPathComponent(), perfil: perfil, proceso: p) { poner(.andando($0)) }
                    let b = Int64((try? d.resourceValues(forKeys: [.fileSizeKey]).fileSize) ?? 0)
                    poner(.listo) { t.destino = d; t.despues = b; t.pcm = pcm; t.segundos = Date().timeIntervalSince(t0) }
                } catch { poner(p.cancelado ? .espera : .error(error.localizedDescription)) }
            }
        }
        alCambiar()
        grupo.notify(queue: .main) { [weak self] in self?.andando = false; self?.alCambiar(); self?.alTerminar(lista) }
    }
}
