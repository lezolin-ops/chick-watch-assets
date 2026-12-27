import AppKit
let base=CommandLine.arguments[1]
let rep=NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:1440,pixelsHigh:1010,bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:0,bitsPerPixel:0)!
NSGraphicsContext.saveGraphicsState();NSGraphicsContext.current=NSGraphicsContext(bitmapImageRep:rep)
NSColor(calibratedRed:1,green:0.985,blue:0.95,alpha:1).setFill();NSRect(x:0,y:0,width:1440,height:1010).fill()
let rows=[[("beak_Front.png","FRONT / OPEN"),("beak_ThreeQuarter.png","3/4 / OPEN"),("beak_Side.png","SIDE / OPEN")],[("beak_open_0.png","CLOSED / 0"),("beak_open_0.5.png","HALF OPEN / 0.5"),("beak_open_1.png","OPEN / 1")]]
for (r,row) in rows.enumerated(){for (i,item) in row.enumerated(){let y=(1-r)*505;let img=NSImage(contentsOfFile:base+"/"+item.0)!;img.draw(in:NSRect(x:i*480,y:y+25,width:480,height:480));(item.1 as NSString).draw(at:NSPoint(x:i*480+14,y:y+6),withAttributes:[.font:NSFont.systemFont(ofSize:14),.foregroundColor:NSColor.darkGray])}}
NSGraphicsContext.restoreGraphicsState();try rep.representation(using:.png,properties:[:])!.write(to:URL(fileURLWithPath:base+"/Beak_Details.png"))
