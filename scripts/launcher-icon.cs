using System;
using System.IO;

// Build-time only, not linked into the shipped program. Original launcher mark:
// the same M polygon, two red bars, 64-unit canvas and palette as the GDI+ art.
// No installed fonts, graphics driver, game assets, or Windows drawing APIs.
public static class CoopLauncherMark {
    static readonly int[] X = {9,9,15,24,33,39,39,32,32,24,16,16};
    static readonly int[] Y = {48,16,16,30,16,16,48,48,29,41,29,48};
    static bool InsideM(double x,double y) {
        bool inside=false;
        for(int i=0,j=X.Length-1;i<X.Length;j=i++) {
            if ((Y[i]>y)!=(Y[j]>y) && x < X[i]+(X[j]-X[i])*(y-Y[i])/(Y[j]-Y[i])) inside=!inside;
        }
        return inside;
    }
    static byte[] Frame(int edge) {
        int maskRowBytes=((edge+31)/32)*4;
        using(var output=new MemoryStream()) using(var w=new BinaryWriter(output)) {
            w.Write(40); w.Write(edge); w.Write(edge*2); w.Write((ushort)1); w.Write((ushort)32);
            w.Write(0); w.Write(edge*edge*4); w.Write(0); w.Write(0); w.Write(0); w.Write(0);
            // Positive DIB height stores the bottom row first. Opaque background
            // means the padded 1-bit AND mask that follows the XOR bitmap is zero.
            for(int y=edge-1;y>=0;--y) for(int x=0;x<edge;++x) {
                int white=0,red=0;
                for(int yy=0;yy<4;++yy) for(int xx=0;xx<4;++xx) {
                    double u=(x*8+xx*2+1)*8.0/edge,v=(y*8+yy*2+1)*8.0/edge;
                    if (v>=16 && v<48 && ((u>=44 && u<49) || (u>=53 && u<58))) ++red;
                    else if (InsideM(u,v)) ++white;
                }
                int bg=16-white-red;
                w.Write((byte)((23*bg+241*white+53*red+8)/16));
                w.Write((byte)((20*bg+246*white+39*red+8)/16));
                w.Write((byte)((19*bg+247*white+157*red+8)/16)); w.Write((byte)255);
            }
            w.Write(new byte[edge*maskRowBytes]); w.Flush(); return output.ToArray();
        }
    }
    public static void WriteIcon(string path) {
        int[] edges={16,32,48,256}; byte[][] frames=new byte[edges.Length][];
        for(int i=0;i<edges.Length;++i) frames[i]=Frame(edges[i]);
        using(var file=File.Create(path)) using(var w=new BinaryWriter(file)) {
            w.Write((ushort)0);w.Write((ushort)1);w.Write((ushort)edges.Length);
            int offset=6+16*edges.Length;
            for(int i=0;i<edges.Length;++i) {
                byte size=edges[i]==256?(byte)0:(byte)edges[i];w.Write(size);w.Write(size);
                w.Write((byte)0);w.Write((byte)0);w.Write((ushort)1);w.Write((ushort)32);
                w.Write(frames[i].Length);w.Write(offset);offset+=frames[i].Length;
            }
            foreach(var frame in frames) w.Write(frame);
        }
    }
}
