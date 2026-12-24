// El disco no gira: es la obra dibujada como surco. De afuera hacia adentro va el tiempo, y el brillo es el volumen real
// de cada instante, igual que en un vinilo se ven más claras las partes fuertes. El brazo marca dónde suena.
import AppKit

final class Disco: Vista {
    static let lado: CGFloat = 300, exterior: CGFloat = 148, primera: CGFloat = 142, ultima: CGFloat = 60, centro: CGFloat = 50
    static let pivote = NSPoint(x: 324, y: 34), largo: CGFloat = 190
    var obra: Obra? { didSet { dibujar() } }
    var tapa: NSImage? { didSet { needsDisplay = true } }
    var renglones: [String] = [] { didSet { if renglones != oldValue { needsDisplay = true } } }
    /// Fracción de la obra. nil: brazo en reposo.
    var avance: Double? { didSet { if avance.map({ Int($0*8000) }) != oldValue.map({ Int($0*8000) }) { needsDisplay = true } } }
    var alSaltar: (Double) -> Void = { _ in }, alTocarCentro: () -> Void = {}
    private var surco: CGImage?, apunta: Double?, arrastra = false, tanda = 0

    override init(frame: NSRect) {
        super.init(frame: frame); dibujar()
        setAccessibilityElement(true); setAccessibilityRole(.image); setAccessibilityLabel("Surco de la obra")
        addTrackingArea(NSTrackingArea(rect: .zero, options: [.mouseMoved, .mouseEnteredAndExited, .activeInKeyWindow, .inVisibleRect], owner: self))
    }
    required init?(coder: NSCoder) { nil }

    private func dibujar() {
        tanda += 1; let t = tanda, o = obra
        DispatchQueue.global(qos: .userInitiated).async { [weak self] in
            let i = Disco.pintar(o, 2)
            DispatchQueue.main.async { guard let self, self.tanda == t else { return }; self.surco = i; self.needsDisplay = true }
        }
    }
    static func pintar(_ o: Obra?, _ escala: Int) -> CGImage? {
        let w = Int(lado)*escala, c = Double(w)/2, k = Double(escala)
        let rE = Double(exterior)*k, r0 = Double(primera)*k, r1 = Double(ultima)*k
        var px = [UInt8](repeating: 0, count: w*w*4)
        // Vueltas reales a 33⅓, hasta donde la pantalla puede separar una de otra.
        let dur = o?.duracion ?? 0, vueltas = max(3, min(dur/1.8, (r0-r1)/2.6))
        var suma: [Float] = [0]; if let s = o?.surco { suma.reserveCapacity(s.count+1); for v in s { suma.append(suma.last! + v) } }
        let n = suma.count - 1
        px.withUnsafeMutableBufferPointer { p in
            let q = UncheckedPuntero(p.baseAddress!)
            suma.withUnsafeBufferPointer { s in
                let s = UncheckedLectura(s.baseAddress!)
                DispatchQueue.concurrentPerform(iterations: w) { y in
                    for x in 0..<w {
                        let dx = Double(x)+0.5-c, dy = Double(y)+0.5-c, r = (dx*dx+dy*dy).squareRoot()
                        let a = min(1, max(0, rE - r)); if a == 0 { continue }
                        let ang = atan2(dy, dx)
                        // Dos luces fijas: el reflejo en moño de todo disco.
                        let l1 = pow(abs(cos(ang - 0.62)), 26), l2 = pow(abs(cos(ang - 2.25)), 60)
                        var v = 0.052
                        if r < r0 && r > r1 && n > 0 {
                            let giro = (ang + .pi)/(2 * .pi), u = (r0-r)/(r0-r1)*vueltas - giro, vuelta = u.rounded(.down), fr = u - vuelta
                            let t = (vuelta + giro)/vueltas, ancho = max(1.0, Double(n)/vueltas/(2 * .pi*r))
                            if t >= 0 && t <= 1 {
                                let i = t*Double(n), a0 = max(0, min(n-1, Int(i - ancho/2))), a1 = min(n, max(a0+1, Int(i + ancho/2)))
                                let e = Double(s.p[a1] - s.p[a0])/Double(a1-a0), pared = 0.5 - 0.5*cos(2 * .pi*fr)
                                v += (e*e*0.21)*(0.4 + 0.6*pared) + (l1*0.30 + l2*0.16)*(0.2 + 0.8*e)*(0.55 + 0.45*pared)
                            } else { v += l1*0.12 + l2*0.06 }
                        } else { v += l1*0.16 + l2*0.08 }
                        if r > rE - 1.6*k { v += 0.07 }
                        let g = UInt8(min(255, max(0, v*255*a))), j = (y*w + x)*4
                        q.p[j] = g; q.p[j+1] = g; q.p[j+2] = UInt8(min(255, Double(g)*1.03)); q.p[j+3] = UInt8(255*a)
                    }
                }
            }
        }
        guard let d = CGDataProvider(data: Data(px) as CFData) else { return nil }
        return CGImage(width: w, height: w, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: w*4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                       bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedLast.rawValue), provider: d, decode: nil, shouldInterpolate: true, intent: .defaultIntent)
    }
    private struct UncheckedPuntero: @unchecked Sendable { let p: UnsafeMutablePointer<UInt8>; init(_ p: UnsafeMutablePointer<UInt8>) { self.p = p } }
    private struct UncheckedLectura: @unchecked Sendable { let p: UnsafePointer<Float>; init(_ p: UnsafePointer<Float>) { self.p = p } }

    private static func radio(_ f: Double) -> CGFloat { primera - CGFloat(f)*(primera - ultima) }
    private let medio = NSPoint(x: lado/2, y: lado/2)

    override func draw(_ sucio: NSRect) {
        guard let g = NSGraphicsContext.current?.cgContext else { return }
        if let surco { g.saveGState(); g.translateBy(x: 0, y: Disco.lado); g.scaleBy(x: 1, y: -1); g.interpolationQuality = .high; g.draw(surco, in: CGRect(x: 0, y: 0, width: Disco.lado, height: Disco.lado)); g.restoreGState() }
        let c = NSRect(x: medio.x-Disco.centro, y: medio.y-Disco.centro, width: 2*Disco.centro, height: 2*Disco.centro)
        if let tapa {
            NSGraphicsContext.saveGraphicsState(); NSBezierPath(ovalIn: c).addClip()
            let z = tapa.size, m = max(c.width/max(1, z.width), c.height/max(1, z.height)), d = NSSize(width: z.width*m, height: z.height*m)
            tapa.draw(in: NSRect(x: medio.x-d.width/2, y: medio.y-d.height/2, width: d.width, height: d.height), from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: [.interpolation: NSImageInterpolation.high.rawValue])
            NSGraphicsContext.restoreGraphicsState()
        } else {
            Color.etiqueta.setFill(); NSBezierPath(ovalIn: c).fill()
            for (i, s) in renglones.prefix(3).enumerated() {
                let f = i == 0 ? Letra.cifra(13) : Letra.texto(9, .medium)
                let t = NSAttributedString(string: s, attributes: [.font: f, .foregroundColor: Color.sobreEtiqueta]), z = t.size()
                t.draw(at: NSPoint(x: medio.x - z.width/2, y: [medio.y - 32, medio.y + 13, medio.y + 25][i]))
            }
        }
        Color.frente.setFill(); NSBezierPath(ovalIn: NSRect(x: medio.x-3, y: medio.y-3, width: 6, height: 6)).fill()
        if let a = apunta, let o = obra {
            let r = Disco.radio(a)
            NSColor.white.withAlphaComponent(0.55).setStroke()
            let p = NSBezierPath(ovalIn: NSRect(x: medio.x-r, y: medio.y-r, width: 2*r, height: 2*r)); p.lineWidth = 1; p.stroke()
            let t = NSAttributedString(string: tiempo(a*o.duracion), attributes: [.font: Letra.cifra(12), .foregroundColor: NSColor.white]), z = t.size()
            let b = NSRect(x: medio.x - z.width/2 - 6, y: medio.y - r - 9, width: z.width+12, height: 18)
            NSColor(white: 0.05, alpha: 0.92).setFill(); NSBezierPath(roundedRect: b, xRadius: 3, yRadius: 3).fill(); t.draw(at: NSPoint(x: b.minX+6, y: b.midY - z.height/2))
        }
        brazo()
    }
    private func brazo() {
        let r = avance.map(Disco.radio) ?? Disco.exterior + 14, p = Disco.pivote, vx = p.x-medio.x, vy = p.y-medio.y, d = hypot(vx, vy)
        let abre = acos(min(1, max(-1, (d*d + r*r - Disco.largo*Disco.largo)/(2*d*r)))), a = atan2(vy, vx) + abre
        let s = NSPoint(x: medio.x + r*cos(a), y: medio.y + r*sin(a)), ux = (s.x-p.x)/Disco.largo, uy = (s.y-p.y)/Disco.largo
        func punto(_ q: CGFloat) -> NSPoint { NSPoint(x: p.x + ux*q, y: p.y + uy*q) }
        func trazo(_ de: CGFloat, _ hasta: CGFloat, _ w: CGFloat, _ c: NSColor) { let b = NSBezierPath(); b.move(to: punto(de)); b.line(to: punto(hasta)); b.lineWidth = w; c.setStroke(); b.stroke() }
        trazo(-20, -9, 9, Color.tinta)
        trazo(-9, Disco.largo - 16, 3, Color.metal)
        trazo(Disco.largo - 19.7, Disco.largo - 0.3, 8.4, Color.metal)
        trazo(Disco.largo - 19, Disco.largo - 1, 7, NSColor(white: 0.88, alpha: 1))
        Color.etiqueta.setFill(); NSBezierPath(ovalIn: NSRect(x: s.x-2, y: s.y-2, width: 4, height: 4)).fill()
        Color.frente.setFill(); Color.metal.setStroke()
        let b = NSBezierPath(ovalIn: NSRect(x: p.x-9, y: p.y-9, width: 18, height: 18)); b.lineWidth = 3; b.fill(); b.stroke()
    }

    private func fraccion(_ e: NSEvent) -> Double? {
        let p = convert(e.locationInWindow, from: nil), r = hypot(p.x-medio.x, p.y-medio.y)
        guard obra != nil, arrastra || (r <= Disco.exterior && r > Disco.centro) else { return nil }
        return Double(min(1, max(0, (Disco.primera-r)/(Disco.primera-Disco.ultima))))
    }
    override func mouseMoved(with e: NSEvent) { let f = fraccion(e); if f != apunta { apunta = f; needsDisplay = true } }
    override func mouseExited(with e: NSEvent) { if !arrastra { apunta = nil; needsDisplay = true } }
    override func mouseDown(with e: NSEvent) {
        let p = convert(e.locationInWindow, from: nil)
        if hypot(p.x-medio.x, p.y-medio.y) <= Disco.centro { alTocarCentro(); return }
        if let f = fraccion(e) { arrastra = true; apunta = f; needsDisplay = true }
    }
    override func mouseDragged(with e: NSEvent) { if arrastra { mouseMoved(with: e) } }
    override func mouseUp(with e: NSEvent) { if arrastra { if let f = fraccion(e) { alSaltar(f) }; arrastra = false; apunta = nil; needsDisplay = true } }
}
