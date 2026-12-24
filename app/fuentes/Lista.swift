// La lista de reproducción: orden, azar, repetición, M3U8 y lo que se recuerda entre sesiones.
import Foundation

final class Lista {
    enum Repetir: Int { case no, todo, una }
    var pistas: [Pista] = []
    var actual: Pista?
    var repetir = Repetir.no
    var azar = false { didSet { if azar != oldValue { mezclar() } } }
    private var orden: [ObjectIdentifier] = []
    private let cargador: OperationQueue = { let q = OperationQueue(); q.maxConcurrentOperationCount = 4; q.qualityOfService = .utility; return q }()
    var alCargar: () -> Void = {}

    static let archivo: URL = {
        let d = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0].appendingPathComponent("Junco")
        try? FileManager.default.createDirectory(at: d, withIntermediateDirectories: true)
        return d.appendingPathComponent("lista.m3u8")
    }()

    /// Abre carpetas y listas, en orden de nombre.
    static func expandir(_ urls: [URL]) -> [URL] {
        var r: [URL] = []
        for u in urls {
            var dir: ObjCBool = false
            guard FileManager.default.fileExists(atPath: u.path, isDirectory: &dir) else { continue }
            if dir.boolValue {
                let e = FileManager.default.enumerator(at: u, includingPropertiesForKeys: nil, options: [.skipsHiddenFiles, .skipsPackageDescendants])
                let t = (e?.allObjects as? [URL] ?? []).filter { extensionesAudio.contains($0.pathExtension.lowercased()) }
                r += t.sorted { $0.path.localizedStandardCompare($1.path) == .orderedAscending }
            } else if ["m3u", "m3u8"].contains(u.pathExtension.lowercased()) { r += leerM3U(u) }
            else if extensionesAudio.contains(u.pathExtension.lowercased()) { r.append(u) }
        }
        return r
    }
    @discardableResult func agregar(_ urls: [URL], en i: Int? = nil) -> [Pista] {
        let n = Lista.expandir(urls).map { Pista($0) }
        pistas.insert(contentsOf: n, at: min(i ?? pistas.count, pistas.count))
        for p in n { cargar(p) }
        mezclar()
        return n
    }
    func cargar(_ p: Pista) { cargador.addOperation { [weak self] in p.cargar { self?.alCargar() } } }
    func quitar(_ i: IndexSet) { for k in i.reversed() { pistas.remove(at: k) }; mezclar() }
    /// Mueve filas al lugar `a`, contado antes de sacarlas.
    func mover(_ i: IndexSet, a: Int) -> Int {
        let m = i.map { pistas[$0] }, d = a - i.filter { $0 < a }.count
        for k in i.reversed() { pistas.remove(at: k) }
        pistas.insert(contentsOf: m, at: d)
        return d
    }
    /// Al azar cada obra suena una vez antes de repetir; empieza por la actual.
    private func mezclar() {
        orden = pistas.map { ObjectIdentifier($0) }.shuffled()
        if let a = actual, let k = orden.firstIndex(of: ObjectIdentifier(a)) { orden.swapAt(0, k) }
    }
    /// `pedida`: el usuario tocó «siguiente», así que repetir una no aplica.
    func vecina(_ d: Int, pedida: Bool) -> Pista? {
        guard !pistas.isEmpty else { return nil }
        guard let a = actual else { return pistas.first }
        if repetir == .una && !pedida { return a }
        let fila: [Pista]
        if azar { let m = Dictionary(uniqueKeysWithValues: pistas.map { (ObjectIdentifier($0), $0) }); fila = orden.compactMap { m[$0] } } else { fila = pistas }
        guard let i = fila.firstIndex(where: { $0 === a }) else { return fila.first }
        var k = i + d
        // Las que no se pueden abrir se saltean.
        for _ in fila {
            if k < 0 || k >= fila.count { guard repetir == .todo || (pedida && repetir == .una) else { return nil }; k = (k + fila.count) % fila.count }
            if fila[k].error == nil { return fila[k] }
            k += d
        }
        return nil
    }

    static func leerM3U(_ u: URL) -> [URL] {
        guard let d = try? Data(contentsOf: u) else { return [] }
        let t = String(data: d, encoding: .utf8) ?? String(data: d, encoding: .isoLatin1) ?? ""
        return t.split(whereSeparator: \.isNewline).map { $0.trimmingCharacters(in: .whitespaces) }.filter { !$0.isEmpty && !$0.hasPrefix("#") }.compactMap {
            if $0.hasPrefix("file://") { return URL(string: $0) }
            if $0.contains("://") { return nil }
            return URL(fileURLWithPath: $0, relativeTo: u.deletingLastPathComponent()).standardizedFileURL
        }.filter { extensionesAudio.contains($0.pathExtension.lowercased()) }
    }
    func escribirM3U(_ u: URL) throws {
        var s = "#EXTM3U\n"; let base = u.deletingLastPathComponent().path + "/"
        for p in pistas {
            let nombre = (p.artista.isEmpty ? "" : p.artista + " - ") + p.titulo
            s += "#EXTINF:\(Int(p.duracion.rounded())),\(nombre.components(separatedBy: .newlines).joined(separator: " "))\n"
            let r = p.url.path.hasPrefix(base) ? String(p.url.path.dropFirst(base.count)) : p.url.path
            s += (r.hasPrefix("#") ? "./" + r : r) + "\n"
        }
        try s.write(to: u, atomically: true, encoding: .utf8)
    }
    var recuerda = true
    func recordar() { guard recuerda else { return }; try? escribirM3U(Lista.archivo) }
}
