// Lectura de audio: .petal con la biblioteca de Junco, que distingue sola los dos formatos; el resto con lo que trae macOS.
import AVFoundation

protocol Fuente: AnyObject {
    var hz: Double { get }
    var pares: Int { get }
    var bits: Int { get }
    var canales: Int { get }
    func leer(_ inicio: Int, _ n: Int, _ izq: UnsafeMutablePointer<Float>, _ der: UnsafeMutablePointer<Float>) throws
}

func abrirFuente(_ url: URL) throws -> Fuente {
    guard FileManager.default.fileExists(atPath: url.path) else { throw ErrorJunco("El archivo ya no está en su lugar.") }
    return url.pathExtension.lowercased() == "petal" ? try LectorPetal(url) : try LectorMac(url)
}

final class LectorPetal: Fuente {
    private let p: OpaquePointer
    let datos: junco_datos
    var hz: Double { Double(datos.hz) }
    var pares: Int { Int(datos.pares) }
    var bits: Int { Int(datos.bits) }
    let canales = 2
    init(_ url: URL) throws {
        var e = [CChar](repeating: 0, count: Int(JUNCO_ERROR))
        guard let q = url.withUnsafeFileSystemRepresentation({ junco_abrir($0!, &e) }) else { throw ErrorJunco(String(cString: e)) }
        p = q; datos = junco_describir(q)
    }
    deinit { junco_cerrar(p) }
    func leer(_ i: Int, _ n: Int, _ a: UnsafeMutablePointer<Float>, _ b: UnsafeMutablePointer<Float>) throws {
        var e = [CChar](repeating: 0, count: Int(JUNCO_ERROR))
        guard junco_leer_float(p, UInt32(i), UInt32(n), a, b, &e) != 0 else { throw ErrorJunco(String(cString: e)) }
    }
    func leerPCM(_ i: Int, _ n: Int, _ d: UnsafeMutableRawPointer) throws {
        var e = [CChar](repeating: 0, count: Int(JUNCO_ERROR))
        guard junco_leer(p, UInt32(i), UInt32(n), d, &e) != 0 else { throw ErrorJunco(String(cString: e)) }
    }
    var verificado: Bool { junco_verificado(p) != 0 }
    var etiquetas: Etiquetas {
        var r = Etiquetas(), i = 0
        var k: UnsafePointer<CChar>?, v: UnsafePointer<UInt8>?, nk = 0, nv = 0
        while junco_etiqueta(p, i, &k, &nk, &v, &nv) != 0 {
            i += 1
            let clave = String(decoding: UnsafeRawBufferPointer(start: k, count: nk), as: UTF8.self)
            if clave == "COVER" { r.tapa = Data(bytes: v!, count: nv) }
            else { r.campos.append((clave, String(decoding: UnsafeBufferPointer(start: v, count: nv), as: UTF8.self))) }
        }
        return r
    }
}

final class LectorMac: Fuente {
    private let f: AVAudioFile
    private var buf: AVAudioPCMBuffer?
    let bits: Int
    var hz: Double { f.processingFormat.sampleRate }
    var pares: Int { Int(f.length) }
    var canales: Int { Int(f.processingFormat.channelCount) }
    init(_ url: URL) throws {
        do { f = try AVAudioFile(forReading: url) } catch { throw ErrorJunco("macOS no puede leer este archivo.") }
        guard f.length > 0 else { throw ErrorJunco("El archivo no tiene audio.") }
        bits = profundidad(f.fileFormat.streamDescription.pointee, url)
    }
    func leer(_ i: Int, _ n: Int, _ a: UnsafeMutablePointer<Float>, _ b: UnsafeMutablePointer<Float>) throws {
        if buf == nil || Int(buf!.frameCapacity) < n { buf = AVAudioPCMBuffer(pcmFormat: f.processingFormat, frameCapacity: AVAudioFrameCount(n)) }
        guard let buf else { throw ErrorJunco("No alcanza la memoria.") }
        if Int(f.framePosition) != i { f.framePosition = AVAudioFramePosition(i) }
        var hecho = 0
        while hecho < n {
            try f.read(into: buf, frameCount: AVAudioFrameCount(n - hecho))
            let m = Int(buf.frameLength)
            // Algunos MP3 anuncian unas muestras de más: se completa con silencio.
            if m == 0 { for j in hecho..<n { a[j] = 0; b[j] = 0 }; return }
            let c = buf.floatChannelData!
            (a + hecho).update(from: c[0], count: m)
            (b + hecho).update(from: c[canales > 1 ? 1 : 0], count: m)
            hecho += m
        }
    }
}

/// Bits enteros por muestra; 0 si el formato no los tiene (con pérdida o coma flotante).
func profundidad(_ d: AudioStreamBasicDescription, _ url: URL) -> Int {
    switch d.mFormatID {
    case kAudioFormatLinearPCM: return d.mFormatFlags & kAudioFormatFlagIsFloat != 0 ? 0 : Int(d.mBitsPerChannel)
    case kAudioFormatAppleLossless: return [1: 16, 2: 20, 3: 24, 4: 32][Int(d.mFormatFlags)] ?? 0
    case kAudioFormatFLAC:
        guard let i = InfoFlac(url) else { return 0 }
        return i.bits
    default: return 0
    }
}

/// Bloque STREAMINFO: precisión, longitud y MD5 del audio original.
struct InfoFlac {
    let bits: Int, pares: Int64, md5: Data
    init?(_ url: URL) {
        guard let f = try? FileHandle(forReadingFrom: url), let h = try? f.read(upToCount: 42), h.count == 42,
              h.prefix(4) == Data("fLaC".utf8), h[4] & 127 == 0 else { return nil }
        try? f.close()
        let v = h[18..<26].reduce(UInt64(0)) { $0 << 8 | UInt64($1) }
        bits = Int(v >> 36 & 31) + 1; pares = Int64(v & 0xf_ffff_ffff); md5 = h.subdata(in: 26..<42)
    }
}
