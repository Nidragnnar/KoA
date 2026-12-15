// Importação de arte desenhada maior que o sprite do jogo (usado por importar_arte.ps1)
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public static class ImportarArte {
    static int[] Pixels(Bitmap b) {
        var d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        var p = new int[b.Width * b.Height];
        Marshal.Copy(d.Scan0, p, 0, p.Length);
        b.UnlockBits(d);
        return p;
    }

    static Bitmap DePixels(int[] p, int w, int h) {
        var b = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        var d = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        Marshal.Copy(p, 0, d.Scan0, p.Length);
        b.UnlockBits(d);
        return b;
    }

    // A área com desenho (alfa acima de 24)
    public static Rectangle Conteudo(string arquivo) {
        using (var b = new Bitmap(arquivo)) {
            var p = Pixels(b);
            int x0 = b.Width, y0 = b.Height, x1 = -1, y1 = -1;
            for (int y = 0; y < b.Height; y++)
                for (int x = 0; x < b.Width; x++)
                    if (((p[y * b.Width + x] >> 24) & 255) > 24) {
                        if (x < x0) x0 = x; if (x > x1) x1 = x;
                        if (y < y0) y0 = y; if (y > y1) y1 = y;
                    }
            return x1 < 0 ? new Rectangle(0, 0, b.Width, b.Height) : new Rectangle(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
        }
    }

    // Recorta `area` do arquivo, reduz por `escala` (0 = o que couber em w×h) e põe no sprite w×h com a base no meio da borda de baixo.
    // Depois deixa o alfa duro (sem meio-transparente) e, se pedido, contorna de escuro o que é opaco
    public static void Converter(string origem, Rectangle area, int w, int h, double escala, bool contorno, int corContorno, string destino) {
        using (var src = new Bitmap(origem)) {
            if (escala <= 0) escala = Math.Min((double)w / area.Width, (double)h / area.Height);
            int dw = Math.Max(1, (int)Math.Round(area.Width * escala)), dh = Math.Max(1, (int)Math.Round(area.Height * escala));
            using (var tela = new Bitmap(w, h, PixelFormat.Format32bppArgb))
            using (var g = Graphics.FromImage(tela)) {
                g.Clear(Color.Transparent);
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                g.PixelOffsetMode = PixelOffsetMode.HighQuality;
                g.CompositingMode = CompositingMode.SourceCopy;
                using (var atr = new ImageAttributes()) {
                    atr.SetWrapMode(WrapMode.TileFlipXY);  // sem borda fantasma ao reduzir
                    g.DrawImage(src, new Rectangle((w - dw) / 2, h - dh, dw, dh), area.X, area.Y, area.Width, area.Height, GraphicsUnit.Pixel, atr);
                }
                var p = Pixels(tela);
                for (int i = 0; i < p.Length; i++) {
                    int a = (p[i] >> 24) & 255;
                    p[i] = a < 110 ? 0 : (p[i] | unchecked((int)0xFF000000));
                }
                if (contorno) {
                    var c = (int[])p.Clone();
                    for (int y = 0; y < h; y++)
                        for (int x = 0; x < w; x++) {
                            if (((p[y * w + x] >> 24) & 255) != 0) continue;
                            bool vizinho = (x > 0 && ((p[y * w + x - 1] >> 24) & 255) != 0) || (x < w - 1 && ((p[y * w + x + 1] >> 24) & 255) != 0) ||
                                           (y > 0 && ((p[(y - 1) * w + x] >> 24) & 255) != 0) || (y < h - 1 && ((p[(y + 1) * w + x] >> 24) & 255) != 0);
                            if (vizinho) c[y * w + x] = corContorno | unchecked((int)0xFF000000);
                        }
                    p = c;
                }
                using (var saida = DePixels(p, w, h)) saida.Save(destino, ImageFormat.Png);
            }
        }
    }

    // Tile de chão: a imagem inteira reduzida para w×h, opaca
    public static void Tile(string origem, int w, int h, string destino) {
        using (var src = new Bitmap(origem))
        using (var tela = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        using (var g = Graphics.FromImage(tela)) {
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            using (var atr = new ImageAttributes()) {
                atr.SetWrapMode(WrapMode.Tile);  // o tile se repete: a borda mistura com o outro lado
                g.DrawImage(src, new Rectangle(0, 0, w, h), 0, 0, src.Width, src.Height, GraphicsUnit.Pixel, atr);
            }
            var p = Pixels(tela);
            for (int i = 0; i < p.Length; i++) p[i] |= unchecked((int)0xFF000000);
            using (var saida = DePixels(p, w, h)) saida.Save(destino, ImageFormat.Png);
        }
    }

    // As variantes de um chão com a mesma cor média (senão o mapa fica quadriculado e a água, que troca de variante, pisca)
    public static void Igualar(string[] arquivos) {
        var medias = new double[arquivos.Length, 3];
        double[] alvo = new double[3];
        for (int f = 0; f < arquivos.Length; f++) {
            int[] p;
            using (var b = new Bitmap(arquivos[f])) p = Pixels(b);
            for (int c = 0; c < 3; c++) {
                double s = 0;
                foreach (int px in p) s += (px >> (16 - 8 * c)) & 255;
                medias[f, c] = s / p.Length;
                alvo[c] += medias[f, c] / arquivos.Length;
            }
        }
        for (int f = 0; f < arquivos.Length; f++) {
            int w, h;
            int[] p;
            using (var b = new Bitmap(arquivos[f])) { w = b.Width; h = b.Height; p = Pixels(b); }
            for (int i = 0; i < p.Length; i++) {
                int px = p[i], nova = px & unchecked((int)0xFF000000);
                for (int c = 0; c < 3; c++) {
                    int v = (px >> (16 - 8 * c)) & 255;
                    int n = (int)Math.Round(medias[f, c] > 1 ? v * alvo[c] / medias[f, c] : v);  // escala: o escuro continua escuro
                    nova |= Math.Max(0, Math.Min(255, n)) << (16 - 8 * c);
                }
                p[i] = nova;
            }
            using (var saida = DePixels(p, w, h)) saida.Save(arquivos[f], ImageFormat.Png);
        }
    }
}
