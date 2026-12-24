// Frente de aluminio (claro) o anodizado negro (oscuro), según el aspecto del sistema. El único color es el de la etiqueta.
import AppKit

private func par(_ c: UInt32, _ o: UInt32) -> NSColor {
    func h(_ v: UInt32) -> NSColor { NSColor(srgbRed: CGFloat(v >> 16 & 255)/255, green: CGFloat(v >> 8 & 255)/255, blue: CGFloat(v & 255)/255, alpha: 1) }
    let a = h(c), b = h(o)
    return NSColor(name: nil) { $0.bestMatch(from: [.aqua, .darkAqua]) == .darkAqua ? b : a }
}
enum Color {
    static let frente = par(0xd9dad8, 0x1c1d1e), hondo = par(0xcfd0ce, 0x161718)
    static let tinta = par(0x161718, 0xe6e7e4), suave = par(0x55585a, 0x9da0a0), linea = par(0xb9bbb9, 0x37393a)
    static let metal = par(0x8d9191, 0xa9adad), etiqueta = par(0xf2c230, 0xf2c230), sobreEtiqueta = par(0x161718, 0x161718)
}
enum Letra {
    static func cifra(_ t: CGFloat) -> NSFont { NSFont(name: "DINAlternate-Bold", size: t) ?? .monospacedDigitSystemFont(ofSize: t, weight: .bold) }
    static func texto(_ t: CGFloat, _ p: NSFont.Weight = .regular) -> NSFont { .systemFont(ofSize: t, weight: p) }
    static func datos(_ t: CGFloat) -> NSFont { .monospacedDigitSystemFont(ofSize: t, weight: .regular) }
}
func rotulo(_ f: NSFont, _ c: NSColor, _ a: NSTextAlignment = .left) -> NSTextField {
    let t = NSTextField(labelWithString: ""); t.font = f; t.textColor = c; t.alignment = a
    t.lineBreakMode = .byTruncatingTail; t.cell?.usesSingleLineMode = true
    return t
}
class Vista: NSView {
    override var isFlipped: Bool { true }
    override var mouseDownCanMoveWindow: Bool { false }
}

/// Botón de símbolo. Encendido se marca con un punto debajo, como un testigo.
final class Tecla: NSButton {
    private let tam: CGFloat, chica: Bool
    var encendida = false { didSet { needsDisplay = true; setAccessibilityValue(encendida ? "activado" : "desactivado") } }
    init(_ s: String, _ ayuda: String, _ tam: CGFloat, chica: Bool = false, _ t: AnyObject, _ a: Selector) {
        self.tam = tam; self.chica = chica
        super.init(frame: .zero)
        isBordered = false; imagePosition = .imageOnly; target = t; action = a; focusRingType = .exterior
        poner(s, ayuda)
    }
    required init?(coder: NSCoder) { nil }
    func poner(_ s: String, _ ayuda: String) {
        image = NSImage(systemSymbolName: s, accessibilityDescription: ayuda)?.withSymbolConfiguration(.init(pointSize: tam, weight: chica ? .medium : .regular))
        toolTip = ayuda; setAccessibilityLabel(ayuda)
    }
    override func draw(_ r: NSRect) {
        contentTintColor = !isEnabled ? Color.linea : isHighlighted ? Color.suave : chica && !encendida ? Color.suave : Color.tinta
        super.draw(r)
        if encendida { Color.tinta.setFill(); NSBezierPath(ovalIn: NSRect(x: bounds.midX-1.5, y: isFlipped ? bounds.maxY-4 : 1, width: 3, height: 3)).fill() }
    }
}
/// Botón de palabra. `fuerte` es la acción principal del conversor.
final class Palabra: NSButton {
    var fuerte = false
    init(_ s: String, _ t: AnyObject, _ a: Selector) {
        super.init(frame: .zero); title = s; isBordered = false; font = Letra.texto(12, .medium); target = t; action = a
    }
    required init?(coder: NSCoder) { nil }
    override var intrinsicContentSize: NSSize { NSSize(width: (title as NSString).size(withAttributes: [.font: font!]).width.rounded(.up) + (fuerte ? 28 : 20), height: 26) }
    override func draw(_ r: NSRect) {
        let p = NSBezierPath(roundedRect: bounds.insetBy(dx: 0.5, dy: 0.5), xRadius: 4, yRadius: 4)
        if fuerte && isEnabled { (isHighlighted ? Color.etiqueta.withAlphaComponent(0.75) : Color.etiqueta).setFill(); p.fill() }
        else { if isHighlighted { Color.hondo.setFill(); p.fill() }; Color.linea.setStroke(); p.stroke() }
        let c = !isEnabled ? Color.metal : fuerte ? Color.sobreEtiqueta : Color.tinta
        let s = NSAttributedString(string: title, attributes: [.font: font!, .foregroundColor: c]), z = s.size()
        s.draw(at: NSPoint(x: (bounds.width - z.width)/2, y: (bounds.height - z.height)/2))
    }
}
/// Pestañas de texto: la elegida va en tinta y subrayada.
final class Pestanas: Vista {
    let nombres: [String]; var elegida = 0 { didSet { needsDisplay = true } }
    var alElegir: (Int) -> Void = { _ in }
    private var cajas: [NSRect] = []
    private let letra: NSFont
    init(_ n: [String], _ t: CGFloat) {
        nombres = n; letra = Letra.texto(t, .medium); super.init(frame: .zero)
        var x: CGFloat = 0
        for s in n { let w = (s as NSString).size(withAttributes: [.font: letra]).width.rounded(.up); cajas.append(NSRect(x: x, y: 0, width: w, height: 22)); x += w + 16 }
        frame.size = NSSize(width: x, height: 22)
        setAccessibilityElement(true); setAccessibilityRole(.radioGroup)
    }
    required init?(coder: NSCoder) { nil }
    override func draw(_ r: NSRect) {
        for (i, s) in nombres.enumerated() {
            (s as NSString).draw(at: NSPoint(x: cajas[i].minX, y: 2), withAttributes: [.font: letra, .foregroundColor: i == elegida ? Color.tinta : Color.suave])
            if i == elegida { Color.tinta.setFill(); NSRect(x: cajas[i].minX, y: 19, width: cajas[i].width, height: 1.5).fill() }
        }
    }
    override func mouseDown(with e: NSEvent) {
        let p = convert(e.locationInWindow, from: nil)
        if let i = cajas.firstIndex(where: { $0.insetBy(dx: -8, dy: -4).contains(p) }) { elegida = i; alElegir(i) }
    }
    override func accessibilityChildren() -> [Any]? {
        nombres.enumerated().map { i, s in
            let e = Opcion(); e.accion = { [weak self] in self?.elegida = i; self?.alElegir(i) }
            e.setAccessibilityRole(.radioButton); e.setAccessibilityLabel(s); e.setAccessibilityParent(self); e.setAccessibilityValue(i == elegida ? 1 : 0)
            e.setAccessibilityFrameInParentSpace(NSRect(x: cajas[i].minX, y: bounds.height - cajas[i].maxY, width: cajas[i].width, height: 22))
            return e
        }
    }
    private final class Opcion: NSAccessibilityElement { var accion: () -> Void = {}; override func accessibilityPerformPress() -> Bool { accion(); return true } }
}
/// Línea que se arrastra: volumen y avance.
final class Riel: Vista {
    var valor = 0.0 { didSet { if abs(valor - oldValue) > 1e-5 { needsDisplay = true } } }
    var alMover: (Double, Bool) -> Void = { _, _ in }
    var marca = true, activo = true, descripcion: (Double) -> String = { "\(Int($0*100)) %" }
    private(set) var arrastrando = false
    init(_ nombre: String) { super.init(frame: .zero); setAccessibilityElement(true); setAccessibilityRole(.slider); setAccessibilityLabel(nombre) }
    required init?(coder: NSCoder) { nil }
    override func draw(_ r: NSRect) {
        let y = (bounds.height/2).rounded() - 1, m: CGFloat = marca ? 4 : 0, w = bounds.width - 2*m
        Color.linea.setFill(); NSRect(x: m, y: y + (marca ? 0 : 0.5), width: w, height: marca ? 2 : 1).fill()
        guard activo else { return }
        Color.tinta.setFill(); NSRect(x: m, y: y, width: w*valor, height: 2).fill()
        if marca { NSRect(x: (m + w*valor - 1.5).rounded(), y: y - 5, width: 3, height: 12).fill() }
    }
    private func mover(_ e: NSEvent, _ fin: Bool) {
        let m: CGFloat = marca ? 4 : 0
        valor = min(1, max(0, (convert(e.locationInWindow, from: nil).x - m)/(bounds.width - 2*m))); alMover(valor, fin)
    }
    override func mouseDown(with e: NSEvent) { guard activo else { return }; arrastrando = true; mover(e, false) }
    override func mouseDragged(with e: NSEvent) { if arrastrando { mover(e, false) } }
    override func mouseUp(with e: NSEvent) { if arrastrando { arrastrando = false; mover(e, true) } }
    override func accessibilityValue() -> Any? { descripcion(valor) }
    private func paso(_ d: Double) -> Bool { valor = min(1, max(0, valor + d)); alMover(valor, true); return true }
    override func accessibilityPerformIncrement() -> Bool { paso(0.05) }
    override func accessibilityPerformDecrement() -> Bool { paso(-0.05) }
}
