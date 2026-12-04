import AppKit
import Foundation
let args=CommandLine.arguments
let app=NSImage(contentsOfFile:args[1])!
let out=args[2]
func col(_ n:UInt32,_ alpha:CGFloat=1)->NSColor {
 NSColor(srgbRed:CGFloat((n>>16)&255)/255,green:CGFloat((n>>8)&255)/255,blue:CGFloat(n&255)/255,alpha:alpha)
}
func gradient(_ dc:CGContext,_ colors:[NSColor],_ x:CGPoint,_ y:CGPoint){
 let g=CGGradient(colorsSpace:CGColorSpace(name:CGColorSpace.sRGB)!,colors:colors.map{$0.cgColor} as CFArray,locations:nil)!
 dc.drawLinearGradient(g,start:x,end:y,options:[.drawsBeforeStartLocation,.drawsAfterEndLocation])
}
func image(_ im:NSImage,_ r:CGRect) {
 im.draw(in:r,from:.zero,operation:.sourceOver,fraction:1,respectFlipped:true,hints:[.interpolation:NSImageInterpolation.high])
}
var badgeLift:CGFloat=0
func mark(_ c:CGContext,_ x:CGFloat,_ y:CGFloat,_ d:CGFloat){
 let r=CGRect(x:x,y:y,width:d,height:d)
 c.saveGState()
 c.setShadow(offset:CGSize(width:0,height:-1.5),blur:3,color:col(0x122033,0.27).cgColor)
 c.setFillColor(col(0xf7fafc).cgColor);c.fillEllipse(in:r)
 c.restoreGState()
 let inner=r.insetBy(dx:d*0.065,dy:d*0.065)
 c.saveGState();c.addEllipse(in:inner);c.clip()
 gradient(c,[col(0x577990),col(0x38566e)],CGPoint(x:inner.midX,y:inner.maxY),CGPoint(x:inner.midX,y:inner.minY))
 c.restoreGState()
 c.saveGState();c.translateBy(x:0,y:badgeLift)
 c.setStrokeColor(col(0xffffff).cgColor);c.setLineCap(.round);c.setLineJoin(.round);c.setLineWidth(d*0.065)
 let a=x+d*0.5
 c.move(to:CGPoint(x:a,y:y+d*0.72));c.addLine(to:CGPoint(x:a,y:y+d*0.39))
 c.move(to:CGPoint(x:x+d*0.35,y:y+d*0.53));c.addLine(to:CGPoint(x:a,y:y+d*0.38));c.addLine(to:CGPoint(x:x+d*0.65,y:y+d*0.53))
 c.move(to:CGPoint(x:x+d*0.29,y:y+d*0.38));c.addLine(to:CGPoint(x:x+d*0.29,y:y+d*0.27));c.addLine(to:CGPoint(x:x+d*0.71,y:y+d*0.27));c.addLine(to:CGPoint(x:x+d*0.71,y:y+d*0.38));c.strokePath();c.restoreGState()
}
func icon(_ c:CGContext,_ r:CGRect) {
 c.saveGState();c.translateBy(x:r.minX,y:r.minY);c.scaleBy(x:r.width/256,y:r.height/256)
 image(app,CGRect(x:8,y:8,width:240,height:240))
 mark(c,168,12,77)
 c.restoreGState()
}
func canvas(_ w:Int,_ h:Int,_ body:(CGContext)->Void)->Data {
 let rep=NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:w,pixelsHigh:h,bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:0,bitsPerPixel:0)!
 let n=NSGraphicsContext(bitmapImageRep:rep)!
 NSGraphicsContext.saveGraphicsState(); NSGraphicsContext.current=n
 body(n.cgContext)
 NSGraphicsContext.restoreGraphicsState()
 return rep.representation(using:.png,properties:[:])!
}
badgeLift=2
let result=canvas(1024,1024) { c in
 icon(c,CGRect(x:-32,y:32,width:1024,height:1024))
}
try result.write(to:URL(fileURLWithPath:out))
