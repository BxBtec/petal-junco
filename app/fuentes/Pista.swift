// Una obra de la lista y la lectura de sus datos. Las etiquetas de FLAC se leen acá porque macOS no entrega la tapa.
import AVFoundation
import AppKit

final class Pista: NSObject {
    let url: URL
    var titulo: String
    var artista = "", album = ""
    var duracion = 0.0, hz = 0.0, bits = 0, canales = 2
    var bytes: Int64 = 0
    var error: String?
    var cargada = false
    init(_ url: URL) { self.url = url; titulo = url.deletingPathExtension().lastPathComponent }
    var esPetal: Bool { url.pathExtension.lowercased() == "petal" }
    var tipo: String { esPetal ? "petal" : url.pathExtension.lowercased() }
    var formato: String {
        guard cargada, hz > 0 else { return tipo }
        let k = numero(hz / 1000, hz.truncatingRemainder(dividingBy: 1000) == 0 ? 0 : 1)
        return bits > 0 ? "\(tipo) \(bits)/\(k)" : "\(tipo) \(k)"
    }
    var kbps: Int { duracion > 0 ? Int((Double(bytes) * 8 / duracion / 1000).rounded()) : 0 }
}

let extensionesAudio: Set<String> = ["petal", "flac", "wav", "wave", "aif", "aiff", "aifc", "caf", "m4a", "mp3", "aac", "mp4"]
let extensionesConvertibles: Set<String> = ["flac", "wav", "wave", "aif", "aiff", "aifc", "caf", "m4a"]

func numero(_ v: Double, _ d: Int) -> String { String(format: "%.\(d)f", v).replacingOccurrences(of: ".", with: ",") }
func tiempo(_ s: Double) -> String {
    let t = Int(max(0, s.isFinite ? s : 0))
    return t >= 3600 ? String(format: "%d:%02d:%02d", t/3600, t/60%60, t%60) : String(format: "%d:%02d", t/60, t%60)
}
func peso(_ b: Int64) -> String { b >= 1_000_000_000 ? numero(Double(b)/1e9, 2)+" GB" : numero(Double(b)/1e6, 1)+" MB" }

struct ErrorJunco: LocalizedError { let texto: String; init(_ t: String) { texto = t }; var errorDescription: String? { texto } }

/// Claves como en Vorbis (TITLE, ARTIST…). La tapa va aparte.
struct Etiquetas {
    var campos: [(clave: String, valor: String)] = []
    var tapa: Data?
    func primera(_ c: String) -> String? { campos.first { $0.clave == c && !$0.valor.isEmpty }?.valor }

    static func leer(_ url: URL) -> Etiquetas {
        switch url.pathExtension.lowercased() {
        case "petal": return (try? LectorPetal(url))?.etiquetas ?? Etiquetas()
        case "flac": return deFlac(url)
        default: return deMac(url)
        }
    }

    private static func deFlac(_ url: URL) -> Etiquetas {
        var e = Etiquetas()
        guard let f = try? FileHandle(forReadingFrom: url), let m = try? f.read(upToCount: 4), m == Data("fLaC".utf8) else { return e }
        defer { try? f.close() }
        while let h = try? f.read(upToCount: 4), h.count == 4 {
            let largo = Int(h[1]) << 16 | Int(h[2]) << 8 | Int(h[3]), tipo = h[0] & 127
            if tipo == 4 || tipo == 6 {
                guard let d = try? f.read(upToCount: largo), d.count == largo else { return e }
                var c = Cursor(d)
                if tipo == 4 {
                    guard let v = c.le(), c.saltar(v), let n = c.le() else { return e }
                    for _ in 0..<min(n, 10_000) {
                        guard let k = c.le(), let b = c.tomar(k) else { break }
                        let t = String(decoding: b, as: UTF8.self)
                        if let i = t.firstIndex(of: "=") { e.campos.append((t[..<i].uppercased(), String(t[t.index(after: i)...]))) }
                    }
                } else {
                    guard let clase = c.be(), let a = c.be(), c.saltar(a), let b = c.be(), c.saltar(b), c.saltar(16),
                          let n = c.be(), let img = c.tomar(n) else { continue }
                    if clase == 3 || e.tapa == nil { e.tapa = img }
                }
            } else {
                guard let p = try? f.offset(), (try? f.seek(toOffset: p + UInt64(largo))) != nil else { return e }
            }
            if h[0] & 128 != 0 { break }
        }
        return e
    }

    private static func deMac(_ url: URL) -> Etiquetas {
        var e = Etiquetas()
        let espera = DispatchSemaphore(value: 0)
        final class Caja: @unchecked Sendable { var v: [(String, String)] = []; var tapa: Data? }
        let caja = Caja()
        Task.detached {
            defer { espera.signal() }
            let nombres: [AVMetadataKey: String] = [.commonKeyTitle: "TITLE", .commonKeyArtist: "ARTIST", .commonKeyAlbumName: "ALBUM", .commonKeyCreationDate: "DATE", .commonKeyType: "GENRE"]
            guard let m = try? await AVURLAsset(url: url).load(.commonMetadata) else { return }
            for i in m {
                guard let k = i.commonKey else { continue }
                if k == .commonKeyArtwork { caja.tapa = try? await i.load(.dataValue) }
                else if let n = nombres[k], let s = try? await i.load(.stringValue) { caja.v.append((n, s)) }
            }
        }
        espera.wait()
        e.campos = caja.v.map { (clave: $0.0, valor: $0.1) }; e.tapa = caja.tapa
        return e
    }
}

private struct Cursor {
    let d: Data; var i: Int
    init(_ d: Data) { self.d = d; i = d.startIndex }
    mutating func tomar(_ n: Int) -> Data? { guard n >= 0, n <= d.endIndex - i else { return nil }; defer { i += n }; return d.subdata(in: i..<i+n) }
    mutating func saltar(_ n: Int) -> Bool { tomar(n) != nil }
    mutating func le() -> Int? { tomar(4).map { Int($0[0]) | Int($0[1]) << 8 | Int($0[2]) << 16 | Int($0[3]) << 24 } }
    mutating func be() -> Int? { tomar(4).map { Int($0[3]) | Int($0[2]) << 8 | Int($0[1]) << 16 | Int($0[0]) << 24 } }
}

extension Pista {
    /// Se llama fuera del hilo principal; los cambios se aplican en él.
    func cargar(_ listo: @escaping () -> Void) {
        var hz = 0.0, bits = 0, dur = 0.0, canales = 2, fallo: String?
        let bytes = Int64((try? url.resourceValues(forKeys: [.fileSizeKey]).fileSize) ?? 0)
        do {
            let f = try abrirFuente(url)
            hz = f.hz; bits = f.bits; dur = Double(f.pares) / f.hz; canales = f.canales
        } catch { fallo = error.localizedDescription }
        let e = Etiquetas.leer(url)
        DispatchQueue.main.async {
            self.hz = hz; self.bits = bits; self.duracion = dur; self.canales = canales; self.bytes = bytes; self.error = fallo
            if let t = e.primera("TITLE") { self.titulo = t }
            self.artista = e.primera("ARTIST") ?? ""; self.album = e.primera("ALBUM") ?? ""
            self.cargada = true
            listo()
        }
    }
}
