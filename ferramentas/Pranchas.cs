// Recorte de pranchas com vários desenhos (usado por importar_pranchas.ps1): acha cada desenho pelo alfa e o põe no tamanho do jogo
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Linq;
using System.Runtime.InteropServices;

public class Peca { public int[] P; public int W, H; public double Cx; }  // só os pixels dela; Cx = centro de massa

public static class Pranchas {
    const int B = 4;  // a separação trabalha em blocos de 4×4 px

    static int[] Ler(Bitmap b) {
        var d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        var p = new int[b.Width * b.Height];
        Marshal.Copy(d.Scan0, p, 0, p.Length);
        b.UnlockBits(d);
        return p;
    }
    static Bitmap Criar(int[] p, int w, int h) {
        var b = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        var d = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        Marshal.Copy(p, 0, d.Scan0, p.Length);
        b.UnlockBits(d);
        return b;
    }
    static int A(int c) { return (c >> 24) & 255; }

    // Os desenhos da prancha, linha por linha (linhas = quantos há em cada uma), da esquerda para a direita
    public static List<Peca> Separar(string arquivo, int[] linhas) {
        int w, h; int[] p;
        using (var b = new Bitmap(arquivo)) { w = b.Width; h = b.Height; p = Ler(b); }
        int bw = (w + B - 1) / B, bh = (h + B - 1) / B, n = linhas.Sum();
        var cheio = new bool[bw * bh];
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (A(p[y * w + x]) > 60) cheio[y / B * bw + x / B] = true;
        for (int raio = 2; raio >= 0; raio--) {
            var rot = new int[bw * bh];
            var caixas = new List<int[]>();  // x0 y0 x1 y1 área
            var fila = new Stack<int>();
            for (int i = 0; i < cheio.Length; i++) {
                if (!cheio[i] || rot[i] != 0) continue;
                int id = caixas.Count + 1; var c = new[] { bw, bh, -1, -1, 0 };
                rot[i] = id; fila.Push(i);
                while (fila.Count > 0) {
                    int k = fila.Pop(), x = k % bw, y = k / bw;
                    c[0] = Math.Min(c[0], x); c[1] = Math.Min(c[1], y); c[2] = Math.Max(c[2], x); c[3] = Math.Max(c[3], y); c[4]++;
                    int r = raio + 1;
                    for (int yy = Math.Max(0, y - r); yy <= Math.Min(bh - 1, y + r); yy++)
                        for (int xx = Math.Max(0, x - r); xx <= Math.Min(bw - 1, x + r); xx++) {
                            int q = yy * bw + xx;
                            if (cheio[q] && rot[q] == 0) { rot[q] = id; fila.Push(q); }
                        }
                }
                caixas.Add(c);
            }
            if (caixas.Count < n) continue;  // dois desenhos grudados: tenta com menos folga
            var dono = Enumerable.Range(0, caixas.Count).ToArray();
            var vivos = Enumerable.Range(0, caixas.Count).ToList();
            while (vivos.Count > n) {  // pedaço solto (faísca, folha) entra no desenho mais perto
                int m = vivos.OrderBy(v => caixas[v][4]).First(); vivos.Remove(m);
                var a = caixas[m];
                int alvo = vivos.OrderBy(v => { var c = caixas[v]; double dx = Math.Max(0, Math.Max(c[0] - a[2], a[0] - c[2])), dy = Math.Max(0, Math.Max(c[1] - a[3], a[1] - c[3])); return dx * dx + dy * dy; }).First();
                var t = caixas[alvo];
                t[0] = Math.Min(t[0], a[0]); t[1] = Math.Min(t[1], a[1]); t[2] = Math.Max(t[2], a[2]); t[3] = Math.Max(t[3], a[3]); t[4] += a[4];
                for (int i = 0; i < dono.Length; i++) if (dono[i] == m) dono[i] = alvo;
            }
            var porY = vivos.OrderBy(v => caixas[v][1] + caixas[v][3]).ToList();
            var ordem = new List<int>(); int ini = 0;
            foreach (int q in linhas) { ordem.AddRange(porY.Skip(ini).Take(q).OrderBy(v => caixas[v][0] + caixas[v][2])); ini += q; }
            var saida = new List<Peca>();
            foreach (int v in ordem) {
                int x0 = w, y0 = h, x1 = -1, y1 = -1; var c = caixas[v];
                Func<int, int, bool> meu = (x, y) => { int r = rot[y / B * bw + x / B]; return r != 0 && dono[r - 1] == v && A(p[y * w + x]) > 24; };
                for (int y = c[1] * B; y < Math.Min(h, (c[3] + 1) * B); y++) for (int x = c[0] * B; x < Math.Min(w, (c[2] + 1) * B); x++)
                    if (meu(x, y)) { x0 = Math.Min(x0, x); x1 = Math.Max(x1, x); y0 = Math.Min(y0, y); y1 = Math.Max(y1, y); }
                var o = new Peca { W = x1 - x0 + 1, H = y1 - y0 + 1 }; o.P = new int[o.W * o.H];
                double s = 0, m = 0;
                for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (meu(x, y)) { o.P[(y - y0) * o.W + x - x0] = p[y * w + x]; s += x - x0; m++; }
                o.Cx = s / m; saida.Add(o);
            }
            return saida;
        }
        throw new Exception("desenhos grudados em " + arquivo);
    }

    // Reduz a peça para o sprite w×h, com a base embaixo. ex/ey = escala; massa = centra pelo centro de massa (animações não tremem)
    public static void Gravar(Peca o, int w, int h, double ex, double ey, bool massa, bool contorno, bool espelhar, string destino) {
        int dw = Math.Max(1, (int)Math.Round(o.W * ex)), dh = Math.Max(1, (int)Math.Round(o.H * ey)), folga = contorno ? 1 : 0;
        int px = (w - dw) / 2;
        if (massa) {
            px = (int)Math.Round(w / 2.0 - o.Cx * ex);
            if (dw <= w - 2 * folga) px = Math.Max(folga, Math.Min(w - folga - dw, px));  // cabe inteira: não corta
        }
        using (var src = Criar(o.P, o.W, o.H))
        using (var tela = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        using (var g = Graphics.FromImage(tela))
        using (var atr = new ImageAttributes()) {
            g.InterpolationMode = InterpolationMode.HighQualityBicubic; g.PixelOffsetMode = PixelOffsetMode.HighQuality; g.CompositingMode = CompositingMode.SourceCopy;
            atr.SetWrapMode(WrapMode.TileFlipXY);
            g.DrawImage(src, new Rectangle(px, h - folga - dh, dw, dh), 0, 0, o.W, o.H, GraphicsUnit.Pixel, atr);
            if (espelhar) tela.RotateFlip(RotateFlipType.RotateNoneFlipX);
            Salvar(Ler(tela), w, h, contorno, destino);
        }
    }

    // Canteiros: escala pela altura e emenda a metade esquerda com a direita (as cercas ficam, o meio encurta)
    public static void Emendar(Peca o, int w, int h, string destino) {
        double e = Math.Max((double)h / o.H, (double)w / o.W); int meia = w / 2; float src = (float)(meia / e);
        using (var b = Criar(o.P, o.W, o.H))
        using (var tela = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        using (var g = Graphics.FromImage(tela))
        using (var atr = new ImageAttributes()) {
            g.InterpolationMode = InterpolationMode.HighQualityBicubic; g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            atr.SetWrapMode(WrapMode.TileFlipXY);
            g.DrawImage(b, new Rectangle(0, 0, meia, h), 0f, 0f, src, o.H, GraphicsUnit.Pixel, atr);
            g.DrawImage(b, new Rectangle(meia, 0, w - meia, h), o.W - src, 0f, src, o.H, GraphicsUnit.Pixel, atr);
            Salvar(Ler(tela), w, h, false, destino);
        }
    }

    static void Salvar(int[] p, int w, int h, bool contorno, string destino) {
        for (int i = 0; i < p.Length; i++) p[i] = A(p[i]) < 110 ? 0 : (p[i] | unchecked((int)0xFF000000));
        if (contorno) {
            var c = (int[])p.Clone();
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
                int i = y * w + x;
                if (p[i] == 0 && ((x > 0 && p[i - 1] != 0) || (x < w - 1 && p[i + 1] != 0) || (y > 0 && p[i - w] != 0) || (y < h - 1 && p[i + w] != 0))) c[i] = unchecked((int)0xFF16110F);
            }
            p = c;
        }
        using (var s = Criar(p, w, h)) s.Save(destino, ImageFormat.Png);
    }

    // Textura (corte = a parte usada, 1 = inteira) -> bloco lado×lado que emenda dos quatro lados (mistura as bordas), com a cor média pedida (alvo null = a dela)
    static double[][] Bloco(string origem, int lado, int mistura, double[] alvo, double corte, double contraste) {
        int t = lado + mistura; int[] p;
        using (var src = new Bitmap(origem)) using (var b = new Bitmap(t, t, PixelFormat.Format32bppArgb)) using (var g = Graphics.FromImage(b)) using (var atr = new ImageAttributes()) {
            g.InterpolationMode = InterpolationMode.HighQualityBicubic; g.PixelOffsetMode = PixelOffsetMode.HighQuality; atr.SetWrapMode(WrapMode.TileFlipXY);
            g.DrawImage(src, new Rectangle(0, 0, t, t), 0, 0, (int)(src.Width * corte), (int)(src.Height * corte), GraphicsUnit.Pixel, atr);
            p = Ler(b);
        }
        var c = new double[3][];
        for (int k = 0; k < 3; k++) {
            c[k] = new double[lado * lado]; double soma = 0;
            for (int y = 0; y < lado; y++) for (int x = 0; x < lado; x++) {
                double fx = x < mistura ? (x + 0.5) / mistura : 1, fy = y < mistura ? (y + 0.5) / mistura : 1;
                Func<int, int, double> v = (xx, yy) => (p[yy * t + xx] >> (16 - 8 * k)) & 255;
                double cima = v(x, y) * fx + (fx < 1 ? v(x + lado, y) * (1 - fx) : 0);
                double val = cima * fy + (fy < 1 ? (v(x, y + lado) * fx + (fx < 1 ? v(x + lado, y + lado) * (1 - fx) : 0)) * (1 - fy) : 0);
                c[k][y * lado + x] = val; soma += val;
            }
            double media = soma / (lado * lado); for (int i = 0; i < c[k].Length; i++) c[k][i] = media + (c[k][i] - media) * contraste;
            if (alvo != null) { double e = alvo[k] / Math.Max(1, soma / (lado * lado)); for (int i = 0; i < c[k].Length; i++) c[k][i] *= e; }
        }
        return c;
    }
    static void Quadro(double[][] c, int lado, int ox, int oy, int tile, string destino) {
        var p = new int[tile * tile];
        for (int y = 0; y < tile; y++) for (int x = 0; x < tile; x++) {
            int i = ((oy + y) % lado) * lado + ((ox + x) % lado + lado) % lado, v = unchecked((int)0xFF000000);
            for (int k = 0; k < 3; k++) v |= Math.Max(0, Math.Min(255, (int)Math.Round(c[k][i]))) << (16 - 8 * k);
            p[y * tile + x] = v;
        }
        using (var s = Criar(p, tile, tile)) s.Save(destino, ImageFormat.Png);
    }
    // Chão: 16 variantes = bloco contínuo de 4×4 tiles. Água: bloco de 2×2 tiles em 4 quadros (a onda vai e volta)
    public static void Chao(string origem, string prefixo, bool agua, int mistura, double[] alvo, double corte, double contraste) {
        const int T = 32; int lado = agua ? 2 * T : 4 * T; var c = Bloco(origem, lado, mistura, alvo, corte, contraste);
        int[] onda = { 0, 2, 4, 2 };
        for (int v = 0; v < 16; v++)
            if (agua) Quadro(c, lado, v % 2 * T + onda[v / 4], v / 2 % 2 * T, T, prefixo + v + ".png");
            else Quadro(c, lado, v % 4 * T, v / 4 * T, T, prefixo + v + ".png");
    }
    public static double[] Media(string[] arquivos) {
        var s = new double[3]; double n = 0;
        foreach (var f in arquivos) using (var b = new Bitmap(f)) foreach (int px in Ler(b)) { if (A(px) == 0) continue; n++; for (int k = 0; k < 3; k++) s[k] += (px >> (16 - 8 * k)) & 255; }
        return s.Select(x => x / n).ToArray();
    }
}
