// Los cuatro gráficos comparten el lugar y la escala: bandas, curva, mapa de la obra y estéreo. A la derecha, niveles por canal.
import AppKit

final class Graficos: Vista {
    enum Modo: Int { case bandas, curva, mapa, estereo }
    var modo = Modo.bandas { didSet { needsDisplay = true } }
    let vivo = Vivo()
    var obra: Obra? { didSet { imagen = nil; needsDisplay = true } }
    var avance = 0.0
    var alSaltar: (Double) -> Void = { _ in }
    private var imagen: CGImage?
    private let piso: CGFloat = 72, izq: CGFloat = 24, der: CGFloat = 26, pie: CGFloat = 16

    private var caja: NSRect { NSRect(x: izq, y: 4, width: bounds.width-izq-der, height: bounds.height-pie-4) }
    private func y(_ d: Float) -> CGFloat { caja.minY + caja.height*min(1, max(0, CGFloat(-d)/piso)) }
    private let chica: [NSAttributedString.Key: Any] = [.font: NSFont.monospacedDigitSystemFont(ofSize: 9, weight: .regular)]
    private func texto(_ s: String, _ p: NSPoint, _ a: CGFloat = 0.5) {
        var k = chica; k[.foregroundColor] = Color.suave
        let z = (s as NSString).size(withAttributes: k); (s as NSString).draw(at: NSPoint(x: p.x - z.width*a, y: p.y), withAttributes: k)
    }
    private func reglaDb() {
        for d in stride(from: 0, through: 72, by: 12) {
            Color.linea.withAlphaComponent(0.7).setFill(); NSRect(x: caja.minX, y: y(Float(-d)).rounded(), width: caja.width, height: 0.5).fill()
            if d % 24 == 0 { texto(d == 0 ? "0" : "−\(d)", NSPoint(x: caja.minX-5, y: y(Float(-d))-6), 1) }
        }
    }
    override func draw(_ sucio: NSRect) {
        switch modo {
        case .bandas: reglaDb(); bandas()
        case .curva: reglaDb(); curva()
        case .mapa: mapa()
        case .estereo: estereo()
        }
        niveles()
    }
    private func bandas() {
        let w = caja.width/31, marcas = [2: "31", 5: "63", 8: "125", 11: "250", 14: "500", 17: "1k", 20: "2k", 23: "4k", 26: "8k", 29: "16k"]
        var piezas: [NSRect] = []; piezas.reserveCapacity(1600)
        for i in 0..<31 {
            let x = caja.minX + CGFloat(i)*w, a = (w-2.5), alto = caja.maxY - y(vivo.bandas[i])
            // Segmentos de 2 puntos, como un vúmetro de barras.
            for s in 0..<Int(alto/3) { piezas.append(NSRect(x: x+1, y: caja.maxY - CGFloat(s+1)*3 + 1, width: a, height: 2)) }
            let t = ((caja.maxY - y(vivo.topes[i]))/3).rounded(.down)
            if t > 0 { piezas.append(NSRect(x: x+1, y: caja.maxY - t*3 + 1, width: a, height: 1)) }
        }
        Color.tinta.setFill(); NSGraphicsContext.current?.cgContext.fill(piezas)
        for (i, s) in marcas { texto(s, NSPoint(x: caja.minX + (CGFloat(i)+0.5)*w, y: caja.maxY+3)) }
    }
    private func ejeHz() {
        for (f, s) in [(31.5, "31"), (63, "63"), (125, "125"), (250, "250"), (500, "500"), (1000, "1k"), (2000, "2k"), (4000, "4k"), (8000, "8k"), (16000, "16k")] {
            texto(s, NSPoint(x: caja.minX + caja.width*log10(f/20)/3, y: caja.maxY+3))
        }
    }
    private func curva() {
        ejeHz()
        func linea(_ v: (Int) -> Float) -> NSBezierPath {
            let p = NSBezierPath()
            for i in 0..<Vivo.puntos {
                let q = NSPoint(x: caja.minX + caja.width*(CGFloat(i)+0.5)/CGFloat(Vivo.puntos), y: y(v(i)))
                if i == 0 { p.move(to: q) } else { p.line(to: q) }
            }
            return p
        }
        let a = linea { self.vivo.curva[$0] }, r = a.copy() as! NSBezierPath
        r.line(to: NSPoint(x: caja.maxX, y: caja.maxY)); r.line(to: NSPoint(x: caja.minX, y: caja.maxY)); r.close()
        Color.tinta.withAlphaComponent(0.16).setFill(); r.fill()
        Color.tinta.setStroke(); a.lineWidth = 1.25; a.lineJoinStyle = .round; a.stroke()
        if vivo.pesoPromedio > 30 {
            let m = linea { db(self.vivo.promedio[$0]/self.vivo.pesoPromedio) }; m.lineWidth = 1; m.setLineDash([3, 2.5], count: 2, phase: 0); Color.suave.setStroke(); m.stroke()
            texto("a rayas: promedio de lo escuchado", NSPoint(x: caja.maxX, y: caja.minY), 1)
        }
    }
    private func mapa() {
        let c = caja
        if imagen == nil, let o = obra, o.columnas > 0 {
            let w = o.columnas, h = Obra.filas; var p = [UInt8](repeating: 0, count: w*h)
            for x in 0..<w { for r in 0..<h { let v = o.mapa[x*h + r]; p[(h-1-r)*w + x] = UInt8(255 - 255*v*v) } } // máscara: 0 pinta
            if let d = CGDataProvider(data: Data(p) as CFData) { imagen = CGImage(maskWidth: w, height: h, bitsPerComponent: 8, bitsPerPixel: 8, bytesPerRow: w, provider: d, decode: nil, shouldInterpolate: true) }
        }
        if let imagen, let o = obra, let g = NSGraphicsContext.current?.cgContext {
            g.saveGState(); g.translateBy(x: 0, y: c.maxY + c.minY); g.scaleBy(x: 1, y: -1); g.setFillColor(Color.tinta.cgColor); g.interpolationQuality = .medium; g.draw(imagen, in: c); g.restoreGState()
            texto("0:00", NSPoint(x: c.minX, y: c.maxY+3), 0); texto(tiempo(o.duracion), NSPoint(x: c.maxX, y: c.maxY+3), 1)
            Color.etiqueta.setFill(); NSRect(x: c.minX + c.width*avance - 1, y: c.minY, width: 2, height: c.height).fill()
        }
        for (f, s) in [(100.0, "100"), (1000, "1k"), (10000, "10k")] { texto(s, NSPoint(x: c.minX-5, y: c.maxY - c.height*log10(f/20)/3 - 6), 1) }
    }
    private func estereo() {
        let c = caja, m = NSPoint(x: c.midX, y: c.midY - 4), r = c.height/2 - 6
        let e = NSBezierPath(); for a in [CGFloat.pi/4, 3 * .pi/4] { e.move(to: NSPoint(x: m.x - r*cos(a), y: m.y - r*sin(a))); e.line(to: NSPoint(x: m.x + r*cos(a), y: m.y + r*sin(a))) }
        e.appendOval(in: NSRect(x: m.x-r, y: m.y-r, width: 2*r, height: 2*r)); e.lineWidth = 0.5; Color.linea.setStroke(); e.stroke()
        texto("I", NSPoint(x: m.x - r*0.71 - 9, y: m.y - r*0.71 - 9)); texto("D", NSPoint(x: m.x + r*0.71 + 9, y: m.y - r*0.71 - 9))
        if !vivo.traza.isEmpty {
            let p = NSBezierPath(), k = r/2 // centro hacia arriba, lados hacia los costados: lo mismo que hace la púa
            for (i, v) in vivo.traza.enumerated() { let q = NSPoint(x: m.x + CGFloat(v.1 - v.0)*k*1.4, y: m.y - CGFloat(v.0 + v.1)*k*1.4); if i == 0 { p.move(to: q) } else { p.line(to: q) } }
            p.lineWidth = 0.7; Color.tinta.withAlphaComponent(0.8).setStroke()
            NSGraphicsContext.saveGraphicsState(); NSBezierPath(ovalIn: NSRect(x: m.x-r, y: m.y-r, width: 2*r, height: 2*r)).addClip(); p.stroke(); NSGraphicsContext.restoreGraphicsState()
        }
        let b = NSRect(x: c.midX-80, y: c.maxY - 1, width: 160, height: 1); Color.linea.setFill(); b.fill(); NSRect(x: b.midX, y: b.minY-2, width: 1, height: 5).fill()
        Color.tinta.setFill(); NSRect(x: b.midX + 80*CGFloat(vivo.correlacion) - 1.5, y: b.minY-4, width: 3, height: 9).fill()
        texto("opuestos", NSPoint(x: b.minX-6, y: b.minY-6), 1); texto("iguales", NSPoint(x: b.maxX+6, y: b.minY-6), 0)
    }
    private func niveles() {
        for i in 0..<2 {
            let x = bounds.maxX - 14 + CGFloat(i)*8, t = y(vivo.nivel[i])
            Color.linea.withAlphaComponent(0.7).setFill(); NSRect(x: x, y: caja.minY, width: 5, height: caja.height).fill()
            Color.tinta.setFill(); NSRect(x: x, y: t, width: 5, height: caja.maxY-t).fill()
            if vivo.pico[i] > Float(-piso) { NSRect(x: x, y: y(vivo.pico[i]), width: 5, height: 1.5).fill() }
            texto(i == 0 ? "I" : "D", NSPoint(x: x+2.5, y: caja.maxY+3))
        }
    }
    override func mouseDown(with e: NSEvent) {
        guard modo == .mapa, obra != nil else { return }
        let p = convert(e.locationInWindow, from: nil); if caja.contains(p) { alSaltar(Double((p.x-caja.minX)/caja.width)) }
    }
}
