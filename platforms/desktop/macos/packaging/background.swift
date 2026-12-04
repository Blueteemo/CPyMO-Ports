import AppKit
import Foundation

let args=CommandLine.arguments
let W:CGFloat=640, H:CGFloat=386
let scale=CGFloat(Double(args[3])!)
let svg=try String(contentsOfFile:args[1],encoding:.utf8)
let rep=NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:Int(W*scale),pixelsHigh:Int(H*scale),bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:0,bitsPerPixel:0)!
let ns=NSGraphicsContext(bitmapImageRep:rep)!
NSGraphicsContext.saveGraphicsState()
NSGraphicsContext.current=ns
let c=ns.cgContext
c.scaleBy(x:scale,y:scale)
func color(_ n:UInt32,_ a:CGFloat=1)->NSColor { NSColor(srgbRed:CGFloat((n>>16)&255)/255,green:CGFloat((n>>8)&255)/255,blue:CGFloat(n&255)/255,alpha:a) }
func rect(_ x:CGFloat,_ top:CGFloat,_ w:CGFloat,_ h:CGFloat)->CGRect { CGRect(x:x,y:H-top-h,width:w,height:h) }
func gradient(_ a:NSColor,_ b:NSColor,_ aP:CGPoint,_ bP:CGPoint){
 let g=CGGradient(colorsSpace:CGColorSpace(name:CGColorSpace.sRGB)!, colors:[a.cgColor,b.cgColor] as CFArray,locations:[0,1])!
 c.drawLinearGradient(g,start:aP,end:bP,options:[.drawsBeforeStartLocation,.drawsAfterEndLocation])
}
func glow(_ hex:UInt32,_ a:CGFloat,_ x:CGFloat,_ top:CGFloat,_ radius:CGFloat){
 let g=CGGradient(colorsSpace:CGColorSpace(name:CGColorSpace.sRGB)!,colors:[color(hex,a).cgColor,color(hex,0).cgColor] as CFArray,locations:[0,1])!
 let anchor=CGPoint(x:x,y:H-top)
 c.drawRadialGradient(g,startCenter:anchor,startRadius:0,endCenter:anchor,endRadius:radius,options:[])
}
func center(_ line:String,_ top:CGFloat,_ font:NSFont,_ col:NSColor,_ trak:CGFloat=0) {
 let a=NSAttributedString(string:line,attributes:[.font:font,.foregroundColor:col,.kern:trak])
 let s=a.size();a.draw(at:CGPoint(x:(W-s.width)/2,y:H-top-s.height))
}
gradient(color(0xf8fafc),color(0xe6ebf1),CGPoint(x:50,y:H),CGPoint(x:570,y:0))
glow(0xbddfdc,0.36,40,90,290)
glow(0xc9c9ed,0.42,620,92,274)
glow(0xffffff,0.78,320,46,330)

// True release SVG curves. Preserve the stroke weights and hand-drawn glyph shapes.
let attr=try NSRegularExpression(pattern:#"stroke-width="([0-9.]+)" d="([^"]+)""#)
let tok=try NSRegularExpression(pattern:#"[A-Z]|-?\d+(?:\.\d+)?"#)
c.saveGState()
c.translateBy(x:W/2-92,y:H-53)
c.scaleBy(x:184.0/108.0,y:-184.0/108.0)
c.setStrokeColor(color(0x172232).cgColor);c.setLineCap(.round);c.setLineJoin(.round)
for m in attr.matches(in:svg,range:NSRange(svg.startIndex...,in:svg)) {
 let sw=Double(svg[Range(m.range(at:1),in:svg)!])!
 let p=String(svg[Range(m.range(at:2),in:svg)!])
 let tt=tok.matches(in:p,range:NSRange(p.startIndex...,in:p)).map{String(p[Range($0.range,in:p)!])}
 let bez=CGMutablePath();var i=0;var now=CGPoint.zero
 func n()->CGFloat{defer{i+=1};return CGFloat(Double(tt[i])!)}
 func point()->CGPoint{let x=n();let y=n();return CGPoint(x:x,y:y)}
 while i<tt.count {
  let op=tt[i];i+=1
  switch op {
   case "M": now=point();bez.move(to:now)
   case "L": now=point();bez.addLine(to:now)
   case "H": now.x=n();bez.addLine(to:now)
   case "V": now.y=n();bez.addLine(to:now)
   case "Q": let q=point();now=point();bez.addQuadCurve(to:now,control:q)
   case "C": let p1=point();let p2=point();now=point();bez.addCurve(to:now,control1:p1,control2:p2)
   case "Z": bez.closeSubpath()
   default: fatalError("Unexpected wordmark path command")
  }
 }
 c.setLineWidth(CGFloat(sw));c.addPath(bez);c.strokePath()
}
c.restoreGState()
center("DESKTOP  /  macOS",110,.monospacedSystemFont(ofSize:10,weight:.medium),color(0x586879),1.15)

for x:CGFloat in [111,369] {
 let r=rect(x,150,160,119)
 let path=CGPath(roundedRect:r,cornerWidth:21,cornerHeight:21,transform:nil)
 c.saveGState()
 c.setShadow(offset:CGSize(width:0,height:-4),blur:12,color:color(0x50647d,0.115).cgColor)
 c.setFillColor(color(0xffffff,0.67).cgColor);c.addPath(path);c.fillPath()
 c.restoreGState()
 c.setStrokeColor(color(0xffffff,0.91).cgColor);c.setLineWidth(1);c.addPath(path);c.strokePath()
}
let ay=H-201.0
c.setStrokeColor(color(0x537080).cgColor);c.setLineWidth(2.4);c.setLineCap(.round);c.setLineJoin(.round)
c.move(to:CGPoint(x:298,y:ay));c.addLine(to:CGPoint(x:342,y:ay));c.move(to:CGPoint(x:333,y:ay+8));c.addLine(to:CGPoint(x:342,y:ay));c.addLine(to:CGPoint(x:333,y:ay-8));c.strokePath()
center("将 CPyMO 拖入应用程序",309,.systemFont(ofSize:15,weight:.medium),color(0x263749))
center("Apple 芯片   ·   macOS 27+",343,.systemFont(ofSize:11,weight:.regular),color(0x53657a))
NSGraphicsContext.restoreGraphicsState()
try rep.representation(using:.png,properties:[:])!.write(to:URL(fileURLWithPath:args[2]))

