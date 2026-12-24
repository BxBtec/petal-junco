// Tabla de la lista (se reordena arrastrando) y tabla del conversor.
import AppKit

final class Fila: NSTableRowView {
    var suena = false { didSet { needsDisplay = true } }
    override func drawBackground(in r: NSRect) {
        if isSelected { Color.tinta.withAlphaComponent(isEmphasized ? 0.14 : 0.08).setFill(); bounds.fill() }
        if suena { Color.etiqueta.setFill(); NSRect(x: 0, y: 0, width: 5, height: bounds.height).fill() }
    }
    override func drawSelection(in r: NSRect) {}
    override var interiorBackgroundStyle: NSView.BackgroundStyle { .normal }
}
private final class Celda: NSTableCellView {
    init(_ id: NSUserInterfaceItemIdentifier, _ a: NSTextAlignment, _ f: NSFont) {
        super.init(frame: .zero); identifier = id
        let t = rotulo(f, Color.tinta, a); addSubview(t); textField = t; t.translatesAutoresizingMaskIntoConstraints = false
        NSLayoutConstraint.activate([t.leadingAnchor.constraint(equalTo: leadingAnchor, constant: 2), t.trailingAnchor.constraint(equalTo: trailingAnchor, constant: -2), t.centerYAnchor.constraint(equalTo: centerYAnchor)])
    }
    required init?(coder: NSCoder) { nil }
}
struct Columna { let id: String, ancho: CGFloat, derecha: Bool }

class Tabla: NSTableView {
    var alBorrar: () -> Void = {}, alEntrar: () -> Void = {}
    let marco = NSScrollView()
    init(_ cs: [Columna]) {
        super.init(frame: .zero)
        for c in cs {
            let k = NSTableColumn(identifier: .init(c.id)); k.width = c.ancho; k.minWidth = c.ancho; k.resizingMask = c.ancho == 0 ? .autoresizingMask : []
            if c.ancho == 0 { k.minWidth = 120; k.width = 300 }
            addTableColumn(k)
        }
        headerView = nil; rowHeight = 25; backgroundColor = .clear; style = .plain; intercellSpacing = NSSize(width: 6, height: 0); selectionHighlightStyle = .regular
        allowsMultipleSelection = true; allowsTypeSelect = false; columnAutoresizingStyle = .noColumnAutoresizing; focusRingType = .none
        marco.documentView = self; marco.drawsBackground = false; marco.hasVerticalScroller = true; marco.autohidesScrollers = true; marco.scrollerStyle = .overlay; marco.automaticallyAdjustsContentInsets = false
    }
    required init?(coder: NSCoder) { nil }
    override func keyDown(with e: NSEvent) {
        switch e.keyCode { case 51, 117: alBorrar(); case 36, 76: alEntrar(); default: super.keyDown(with: e) }
    }
    override func menu(for e: NSEvent) -> NSMenu? {
        let r = row(at: convert(e.locationInWindow, from: nil))
        if r >= 0 && !selectedRowIndexes.contains(r) { selectRowIndexes([r], byExtendingSelection: false) }
        return r >= 0 ? menu : nil
    }
    func celda(_ c: NSTableColumn?, _ s: NSAttributedString, _ derecha: Bool) -> NSView {
        let id = c!.identifier, v = makeView(withIdentifier: id, owner: nil) as? Celda ?? Celda(id, derecha ? .right : .left, Letra.texto(13))
        let t = NSMutableAttributedString(attributedString: s), e = NSMutableParagraphStyle(); e.lineBreakMode = .byTruncatingTail; e.alignment = derecha ? .right : .left
        t.addAttribute(.paragraphStyle, value: e, range: NSRange(location: 0, length: t.length)); v.textField!.attributedStringValue = t; v.textField!.alignment = derecha ? .right : .left; v.textField!.lineBreakMode = .byTruncatingTail
        v.toolTip = s.string
        return v
    }
}
func tinte(_ s: String, _ f: NSFont, _ c: NSColor) -> NSAttributedString {
    NSAttributedString(string: s, attributes: [.font: f, .foregroundColor: c])
}

final class TablaLista: NSObject, NSTableViewDataSource, NSTableViewDelegate {
    static let interno = NSPasteboard.PasteboardType("local.junco.filas")
    let vista = Tabla([Columna(id: "n", ancho: 34, derecha: true), Columna(id: "titulo", ancho: 0, derecha: false), Columna(id: "formato", ancho: 92, derecha: true), Columna(id: "peso", ancho: 70, derecha: true), Columna(id: "dura", ancho: 58, derecha: true)])
    let lista: Lista
    var filtro = "" { didSet { rehacer() } }
    private(set) var visibles: [Int] = []
    var alRecibir: ([URL], Int) -> Void = { _, _ in }, alMover: () -> Void = {}
    init(_ l: Lista) {
        lista = l; super.init()
        vista.dataSource = self; vista.delegate = self; vista.registerForDraggedTypes([.fileURL, TablaLista.interno]); vista.setDraggingSourceOperationMask([.move, .copy], forLocal: true); vista.setDraggingSourceOperationMask(.copy, forLocal: false)
        vista.setAccessibilityLabel("Lista de reproducción")
    }
    func rehacer() {
        let q = filtro.trimmingCharacters(in: .whitespaces)
        visibles = lista.pistas.indices.filter { i in
            if q.isEmpty { return true }
            let p = lista.pistas[i]
            return "\(p.titulo) \(p.artista) \(p.album)".range(of: q, options: [.caseInsensitive, .diacriticInsensitive]) != nil
        }
        let s = elegidas; vista.reloadData()
        vista.selectRowIndexes(IndexSet(visibles.indices.filter { k in s.contains { $0 === lista.pistas[visibles[k]] } }), byExtendingSelection: false)
    }
    private var elegidas: [Pista] = []
    func tableViewSelectionDidChange(_ n: Notification) { elegidas = seleccion.map { lista.pistas[$0] } }
    /// Índices en la lista, no en lo visible.
    var seleccion: IndexSet { IndexSet(vista.selectedRowIndexes.filter { $0 < visibles.count }.map { visibles[$0] }) }
    func mostrar(_ p: Pista) { if let k = visibles.firstIndex(where: { lista.pistas[$0] === p }) { vista.scrollRowToVisible(k) } }

    func numberOfRows(in t: NSTableView) -> Int { visibles.count }
    func tableView(_ t: NSTableView, rowViewForRow r: Int) -> NSTableRowView? { let f = Fila(); f.suena = lista.pistas[visibles[r]] === lista.actual; return f }
    func tableView(_ t: NSTableView, viewFor c: NSTableColumn?, row r: Int) -> NSView? {
        let i = visibles[r], p = lista.pistas[i], a = p === lista.actual, dato = Letra.datos(11.5), gris = Color.suave
        switch c!.identifier.rawValue {
        case "n": return vista.celda(c, tinte("\(i+1)", dato, gris), true)
        case "titulo":
            let s = NSMutableAttributedString(attributedString: tinte(p.titulo, Letra.texto(13, a ? .semibold : .regular), p.error == nil ? Color.tinta : gris))
            if let e = p.error { s.append(tinte("   " + e, Letra.texto(12), gris)) } else if !p.artista.isEmpty { s.append(tinte("   " + p.artista, Letra.texto(12), gris)) }
            return vista.celda(c, s, false)
        case "formato": return vista.celda(c, tinte(p.formato, dato, gris), true)
        case "peso": return vista.celda(c, tinte(p.cargada ? peso(p.bytes) : "", dato, gris), true)
        default: return vista.celda(c, tinte(p.cargada && p.error == nil ? tiempo(p.duracion) : "", dato, Color.tinta), true)
        }
    }
    func tableView(_ t: NSTableView, pasteboardWriterForRow r: Int) -> NSPasteboardWriting? {
        let i = NSPasteboardItem(); i.setString(String(visibles[r]), forType: TablaLista.interno); i.setString(lista.pistas[visibles[r]].url.absoluteString, forType: .fileURL); return i
    }
    func tableView(_ t: NSTableView, validateDrop d: NSDraggingInfo, proposedRow r: Int, proposedDropOperation o: NSTableView.DropOperation) -> NSDragOperation {
        t.setDropRow(filtro.isEmpty ? (o == .on ? min(r+1, visibles.count) : r) : visibles.count, dropOperation: .above)
        if d.draggingSource as? NSTableView === vista { return filtro.isEmpty ? .move : [] }
        return .copy
    }
    func tableView(_ t: NSTableView, acceptDrop d: NSDraggingInfo, row r: Int, dropOperation o: NSTableView.DropOperation) -> Bool {
        if d.draggingSource as? NSTableView === vista {
            let f = IndexSet((d.draggingPasteboard.pasteboardItems ?? []).compactMap { $0.string(forType: TablaLista.interno).flatMap(Int.init) }.filter { $0 < lista.pistas.count })
            let q = lista.mover(f, a: r); rehacer(); vista.selectRowIndexes(IndexSet(q..<q+f.count), byExtendingSelection: false); alMover(); return true
        }
        let u = d.draggingPasteboard.readObjects(forClasses: [NSURL.self], options: [.urlReadingFileURLsOnly: true]) as? [URL] ?? []
        alRecibir(u, filtro.isEmpty ? r : lista.pistas.count); return !u.isEmpty
    }
}

final class TablaConversor: NSObject, NSTableViewDataSource, NSTableViewDelegate {
    let vista = Tabla([Columna(id: "margen", ancho: 13, derecha: false), Columna(id: "nombre", ancho: 0, derecha: false), Columna(id: "estado", ancho: 250, derecha: false), Columna(id: "peso", ancho: 150, derecha: true), Columna(id: "ahorro", ancho: 62, derecha: true)])
    let conversor: Conversor
    init(_ c: Conversor) { conversor = c; super.init(); vista.dataSource = self; vista.delegate = self; vista.setAccessibilityLabel("Archivos para convertir") }
    func numberOfRows(in t: NSTableView) -> Int { conversor.trabajos.count }
    func tableView(_ t: NSTableView, rowViewForRow r: Int) -> NSTableRowView? { Fila() }
    func tableView(_ t: NSTableView, viewFor c: NSTableColumn?, row r: Int) -> NSView? {
        let j = conversor.trabajos[r], dato = Letra.datos(11.5), listo: Bool; if case .listo = j.estado { listo = true } else { listo = false }
        switch c!.identifier.rawValue {
        case "margen": return nil
        case "nombre": return vista.celda(c, tinte(j.nombre, Letra.texto(13), Color.tinta), false)
        case "estado":
            let s: String, k: NSColor
            switch j.estado { case .espera: s = "en espera"; k = Color.suave; case .andando(let q): s = q; k = Color.tinta; case .listo: s = "idéntico al original"; k = Color.tinta; case .error(let e): s = e; k = Color.tinta }
            return vista.celda(c, tinte(s, Letra.texto(12), k), false)
        case "peso": return vista.celda(c, tinte(listo ? "\(peso(j.antes)) → \(peso(j.despues))" : peso(j.antes), dato, Color.suave), true)
        default:
            let v = 100*(Double(j.despues)/Double(max(1, j.antes)) - 1)
            return vista.celda(c, tinte(listo ? (v <= 0 ? "−" : "+") + numero(abs(v), 1) + " %" : "", dato, Color.tinta), true)
        }
    }
}
