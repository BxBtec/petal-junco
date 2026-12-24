// Dibuja el ícono: un disco sobre un frente de aluminio, con el brazo apoyado.
import AppKit
let carpeta = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true), sRGB = CGColorSpace(name: CGColorSpace.sRGB)!
func c(_ v: UInt32, _ a: CGFloat = 1) -> CGColor { CGColor(colorSpace: sRGB, components: [CGFloat(v >> 16 & 255)/255, CGFloat(v >> 8 & 255)/255, CGFloat(v & 255)/255, a])! }
for t in [16, 32, 128, 256, 512] { for e in 1...2 {
    let n = t*e, g = CGContext(data: nil, width: n, height: n, bitsPerComponent: 8, bytesPerRow: 0, space: sRGB, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    g.scaleBy(x: CGFloat(n)/1024, y: CGFloat(n)/1024)
    let placa = CGPath(roundedRect: CGRect(x: 100, y: 100, width: 824, height: 824), cornerWidth: 185, cornerHeight: 185, transform: nil)
    g.saveGState(); g.setShadow(offset: CGSize(width: 0, height: -CGFloat(n)*0.01), blur: CGFloat(n)*0.02, color: CGColor(gray: 0, alpha: 0.3)); g.addPath(placa); g.setFillColor(c(0xd9dad8)); g.fillPath(); g.restoreGState()
    let m = CGPoint(x: 480, y: 500)
    func redondo(_ r: CGFloat, _ k: CGColor) { g.setFillColor(k); g.fillEllipse(in: CGRect(x: m.x-r, y: m.y-r, width: 2*r, height: 2*r)) }
    redondo(318, c(0x141516))
    if n >= 64 {
        // Surcos con distinta intensidad, como partes suaves y fuertes de una obra.
        for (i, a) in [0.10, 0.22, 0.30, 0.12, 0.26, 0.34, 0.16, 0.08, 0.24, 0.14].enumerated() { let r = 296 - CGFloat(i)*17; g.setStrokeColor(CGColor(gray: 1, alpha: a)); g.setLineWidth(5); g.strokeEllipse(in: CGRect(x: m.x-r, y: m.y-r, width: 2*r, height: 2*r)) }
    }
    redondo(118, c(0xf2c230)); redondo(17, c(0xd9dad8))
    g.setLineCap(.round); g.setStrokeColor(c(0x8d9191)); g.setLineWidth(20); g.move(to: CGPoint(x: 832, y: 800)); g.addLine(to: CGPoint(x: 690, y: 372)); g.strokePath()
    g.setStrokeColor(c(0xf4f5f3)); g.setLineWidth(42); g.setLineCap(.butt); g.move(to: CGPoint(x: 700, y: 402)); g.addLine(to: CGPoint(x: 675, y: 327)); g.strokePath()
    g.setFillColor(c(0x161718)); g.fillEllipse(in: CGRect(x: 832-44, y: 800-44, width: 88, height: 88))
    let d = CGImageDestinationCreateWithURL(carpeta.appendingPathComponent("icon_\(t)x\(t)\(e == 2 ? "@2x" : "").png") as CFURL, "public.png" as CFString, 1, nil)!
    CGImageDestinationAddImage(d, g.makeImage()!, nil); CGImageDestinationFinalize(d)
} }
