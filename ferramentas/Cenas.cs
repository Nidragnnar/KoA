// Recorte das ilustrações da interface (1.31): cenas em grade, retratos, ícones e o brasão
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;

public static class Cenas {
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
    static int R(int c) { return (c >> 16) & 255; }
    static int G(int c) { return (c >> 8) & 255; }
    static int B(int c) { return c & 255; }
    static int Luz(int c) { return (R(c) * 3 + G(c) * 6 + B(c)) / 10; }

    static Bitmap Reduzir(Bitmap b, RectangleF de, int w, int h) {
        var s = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(s))
        using (var a = new ImageAttributes()) {
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            g.CompositingMode = CompositingMode.SourceCopy;
            a.SetWrapMode(WrapMode.TileFlipXY);
            g.DrawImage(b, new Rectangle(0, 0, w, h), de.X, de.Y, de.Width, de.Height, GraphicsUnit.Pixel, a);
        }
        return s;
    }
    static void Salvar(Bitmap b, string destino, bool opaco) {
        Directory.CreateDirectory(Path.GetDirectoryName(destino));
        if (!opaco) { b.Save(destino, ImageFormat.Png); return; }
        using (var c = b.Clone(new Rectangle(0, 0, b.Width, b.Height), PixelFormat.Format24bppRgb)) c.Save(destino, ImageFormat.Png);
    }

    // As faixas claras (os quadros) entre os vãos escuros, num eixo. `folga`: quanto o pixel pode passar do vão
    static List<int[]> Faixas(int[] p, int w, int h, bool emX, int quantas) {
        int n = emX ? w : h, m = emX ? h : w;
        // Procura o vão perto de cada divisão esperada: a linha mais escura, e dali até onde ela clareia
        Func<int, double> media = i => {
            double s = 0; int k = 0;
            for (int j = 0; j < m; j += 3) { s += Luz(emX ? p[j * w + i] : p[i * w + j]); k++; }
            return s / k;
        };
        var luz = new double[n];
        for (int i = 0; i < n; i++) luz[i] = media(i);
        var cortes = new List<int[]>();
        for (int c = 0; c <= quantas; c++) {
            int meio = Math.Min(n - 1, c * n / quantas), raio = n / quantas / 10;
            int melhor = -1;
            for (int i = Math.Max(0, meio - raio); i < Math.Min(n, meio + raio); i++)
                if (melhor < 0 || luz[i] < luz[melhor]) melhor = i;
            double limite = luz[melhor] + 5.0;
            int a = melhor, b = melhor;
            while (a > 0 && luz[a - 1] <= limite) a--;
            while (b < n - 1 && luz[b + 1] <= limite) b++;
            if (c == 0) a = 0;
            if (c == quantas) b = n - 1;
            cortes.Add(new[] { a, b });
        }
        var r = new List<int[]>();
        for (int c = 0; c < quantas; c++) r.Add(new[] { cortes[c][1] + 1, cortes[c + 1][0] - 1 });
        return r;
    }

    // Uma prancha em grade: cada célula sem o vão, cortada no centro para a proporção pedida e reduzida
    public static string Grade(string arquivo, int colunas, int linhas, string[] destinos, int w, int h, int margem, float alinha = 0.5f) {
        using (var orig = new Bitmap(arquivo))
        using (var b = orig.Clone(new Rectangle(0, 0, orig.Width, orig.Height), PixelFormat.Format32bppArgb)) {
            var p = Ler(b);
            var xs = Faixas(p, b.Width, b.Height, true, colunas);
            var ys = Faixas(p, b.Width, b.Height, false, linhas);
            string txt = "";
            for (int i = 0; i < destinos.Length; i++) {
                if (destinos[i] == "-") continue;
                int[] x = xs[i % colunas], y = ys[i / colunas];
                float cw = x[1] - x[0] + 1 - 2 * margem, ch = y[1] - y[0] + 1 - 2 * margem;
                float fw = Math.Min(cw, ch * w / h), fh = fw * h / w;
                var de = new RectangleF(x[0] + margem + (cw - fw) / 2, y[0] + margem + (ch - fh) * alinha, fw, fh);
                using (var s = Reduzir(b, de, w, h)) Salvar(s, destinos[i], true);
                txt += string.Format("{0:0}x{1:0} ", cw, ch);
            }
            return txt;
        }
    }
    // 1.39: um retrato a partir de outro: espelhado e, com "barba", o preto da barba vira ruivo (o emissário não é a cara do líder)
    public static void Adaptar(string arquivo, string destino, bool barba, float r, float g, float b) {
        using (var i = new Bitmap(arquivo)) using (var o = new Bitmap(i.Width, i.Height, PixelFormat.Format32bppArgb)) {
            for (int y = 0; y < i.Height; y++) for (int x = 0; x < i.Width; x++) {
                Color c = i.GetPixel(x, y); double R = c.R * r, G = c.G * g, B = c.B * b;
                if (barba) {
                    double dx = (x - i.Width * 0.5) / (i.Width * 0.205), dy = (y - i.Height * 0.65) / (i.Height * 0.2), d = Math.Sqrt(dx * dx + dy * dy), v = Math.Max(c.R, Math.Max(c.G, c.B));
                    double q = Math.Max(0, Math.Min(1, (1.08 - d) * 7)) * Math.Max(0, Math.Min(1, (105 - v) / 35.0));
                    double l = 0.3 * c.R + 0.59 * c.G + 0.11 * c.B; R = R * (1 - q) + (24 + l * 2.2) * q; G = G * (1 - q) + (10 + l * 0.95) * q; B = B * (1 - q) + (7 + l * 0.45) * q;
                }
                o.SetPixel(i.Width - 1 - x, y, Color.FromArgb(c.A, (int)Math.Min(255, R), (int)Math.Min(255, G), (int)Math.Min(255, B)));
            }
            o.Save(destino, ImageFormat.Png);
        }
    }

    public static void Redimensionar(string arquivo, string destino, int w, int h) {
        using (var orig = new Bitmap(arquivo)) {
            float fw = Math.Min(orig.Width, orig.Height * (float)w / h), fh = fw * h / w;
            using (var s = Reduzir(orig, new RectangleF((orig.Width - fw) / 2, (orig.Height - fh) / 2, fw, fh), w, h)) Salvar(s, destino, true);
        }
    }

    // Paleta de 256 cores por imagem, sem pontilhado: corte mediano e três voltas de ajuste (k-means)
    public static void Compactar(string arquivo) {
        int w, h; int[] p;
        using (var b = new Bitmap(arquivo)) { w = b.Width; h = b.Height; p = Ler(b); }
        var conta = new Dictionary<int, int>();
        foreach (int c in p) { int k = c & 0xFFFFFF, n; conta.TryGetValue(k, out n); conta[k] = n + 1; }
        var cores = new int[conta.Count]; conta.Keys.CopyTo(cores, 0);
        var pesos = new int[cores.Length]; for (int i = 0; i < cores.Length; i++) pesos[i] = conta[cores[i]];
        Func<int, int, int> canal = (c, e) => (c >> (16 - 8 * e)) & 255;
        var caixas = new List<int[]>(); caixas.Add(new[] { 0, cores.Length });
        var nota = new List<double[]>();
        Func<int[], double[]> medir = cx => {  // a pior variação da caixa e em que canal
            double melhor = 0, eixo = 0;
            for (int e = 0; e < 3; e++) {
                double s = 0, s2 = 0, n = 0;
                for (int i = cx[0]; i < cx[1]; i++) { double v = canal(cores[i], e), q = pesos[i]; s += v * q; s2 += v * v * q; n += q; }
                double var = s2 - s * s / Math.Max(1, n);
                if (var > melhor) { melhor = var; eixo = e; }
            }
            return new[] { melhor, eixo };
        };
        nota.Add(medir(caixas[0]));
        while (caixas.Count < 256) {
            int m = 0; for (int i = 1; i < nota.Count; i++) if (nota[i][0] > nota[m][0]) m = i;
            if (nota[m][0] <= 0) break;
            int a = caixas[m][0], z = caixas[m][1], e = (int)nota[m][1];
            var chaves = new int[z - a]; for (int i = a; i < z; i++) chaves[i - a] = canal(cores[i], e);
            var ordem = new int[z - a]; for (int i = 0; i < ordem.Length; i++) ordem[i] = i;
            Array.Sort(chaves, ordem);
            var nc = new int[z - a]; var np = new int[z - a]; double s = 0, n = 0;
            for (int i = 0; i < ordem.Length; i++) { nc[i] = cores[a + ordem[i]]; np[i] = pesos[a + ordem[i]]; s += (double)chaves[i] * np[i]; n += np[i]; }
            Array.Copy(nc, 0, cores, a, nc.Length); Array.Copy(np, 0, pesos, a, np.Length);
            int corte = 1; while (corte < chaves.Length - 1 && chaves[corte] <= s / n) corte++;
            caixas[m] = new[] { a, a + corte }; nota[m] = medir(caixas[m]);
            caixas.Add(new[] { a + corte, z }); nota.Add(medir(caixas[caixas.Count - 1]));
        }
        int K = caixas.Count; var de = new int[cores.Length]; var centro = new double[K, 3];
        for (int k = 0; k < K; k++) for (int i = caixas[k][0]; i < caixas[k][1]; i++) de[i] = k;
        for (int volta = 0; volta < 4; volta++) {
            var soma = new double[K, 4];
            for (int i = 0; i < cores.Length; i++) { for (int e = 0; e < 3; e++) soma[de[i], e] += (double)canal(cores[i], e) * pesos[i]; soma[de[i], 3] += pesos[i]; }
            for (int k = 0; k < K; k++) if (soma[k, 3] > 0) for (int e = 0; e < 3; e++) centro[k, e] = soma[k, e] / soma[k, 3];
            if (volta == 3) break;
            for (int i = 0; i < cores.Length; i++) {
                double melhor = 1e18, r = canal(cores[i], 0), g = canal(cores[i], 1), b = canal(cores[i], 2);
                for (int k = 0; k < K; k++) {
                    double x = r - centro[k, 0], y = g - centro[k, 1], z = b - centro[k, 2], d = x * x + y * y + z * z;
                    if (d < melhor) { melhor = d; de[i] = k; }
                }
            }
        }
        var indice = new Dictionary<int, byte>(); for (int i = 0; i < cores.Length; i++) indice[cores[i]] = (byte)de[i];
        using (var s = new Bitmap(w, h, PixelFormat.Format8bppIndexed)) {
            var pal = s.Palette;
            for (int k = 0; k < 256; k++) pal.Entries[k] = k < K ? Color.FromArgb((int)Math.Round(centro[k, 0]), (int)Math.Round(centro[k, 1]), (int)Math.Round(centro[k, 2])) : Color.Black;
            s.Palette = pal;
            var d = s.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format8bppIndexed);
            var linha = new byte[w];
            for (int y = 0; y < h; y++) { for (int x = 0; x < w; x++) linha[x] = indice[p[y * w + x] & 0xFFFFFF]; Marshal.Copy(linha, 0, d.Scan0 + y * d.Stride, w); }
            s.UnlockBits(d);
            s.Save(arquivo, ImageFormat.Png);
        }
    }

    // O fundo branco (quando a prancha não veio transparente) sai a partir das beiradas
    static void TirarFundo(int[] p, int w, int h) {
        if (A(p[4 * w + 4]) < 128) return;
        var fila = new Queue<int>();
        var visto = new bool[p.Length];
        Action<int> por = i => { if (!visto[i] && Math.Min(R(p[i]), Math.Min(G(p[i]), B(p[i]))) > 225) { visto[i] = true; fila.Enqueue(i); } };
        for (int x = 0; x < w; x++) { por(x); por((h - 1) * w + x); }
        for (int y = 0; y < h; y++) { por(y * w); por(y * w + w - 1); }
        while (fila.Count > 0) {
            int i = fila.Dequeue(), x = i % w, y = i / w;
            p[i] = 0;
            if (x > 0) por(i - 1);
            if (x < w - 1) por(i + 1);
            if (y > 0) por(i - w);
            if (y < h - 1) por(i + w);
        }
    }
    static Rectangle Caixa(int[] p, int w, Rectangle em) {
        int x0 = em.Right, y0 = em.Bottom, x1 = -1, y1 = -1;
        for (int y = em.Top; y < em.Bottom; y++)
            for (int x = em.Left; x < em.Right; x++)
                if (A(p[y * w + x]) > 100) { x0 = Math.Min(x0, x); x1 = Math.Max(x1, x); y0 = Math.Min(y0, y); y1 = Math.Max(y1, y); }
        return x1 < 0 ? Rectangle.Empty : Rectangle.FromLTRB(x0, y0, x1 + 1, y1 + 1);
    }
    // Um ícone por célula, no centro de um quadrado transparente. `branco`: só o contorno conta (símbolos tingidos)
    public static void Icones(string arquivo, int colunas, int linhas, string[] destinos, int lado, bool branco) {
        using (var orig = new Bitmap(arquivo)) {
            int w = orig.Width, h = orig.Height;
            var p = Ler(orig);
            TirarFundo(p, w, h);
            using (var b = Criar(p, w, h))
                for (int i = 0; i < destinos.Length; i++) {
                    if (destinos[i] == "-") continue;
                    var c = Caixa(p, w, new Rectangle(i % colunas * w / colunas, i / colunas * h / linhas, w / colunas, h / linhas));
                    float l = Math.Max(c.Width, c.Height) * lado / (lado - (branco ? 0f : 2f));
                    using (var s = Reduzir(b, new RectangleF(c.X + c.Width / 2f - l / 2, c.Y + c.Height / 2f - l / 2, l, l), lado, lado)) {
                        var q = Ler(s);
                        for (int k = 0; k < q.Length; k++) {
                            int a = A(q[k]);
                            if (branco) {  // branco com um leve sombreado nas linhas de dentro
                                int v = Math.Max(150, Math.Min(255, a > 0 ? Luz(q[k]) : 0));
                                q[k] = a < 110 ? 0 : unchecked((int)0xFF000000) | v << 16 | v << 8 | v;
                            } else q[k] = a < 100 ? 0 : q[k] | unchecked((int)0xFF000000);
                        }
                        using (var f = Criar(q, lado, lado)) Salvar(f, destinos[i], false);
                    }
                }
        }
    }

    static bool Segunda(string div, int x, int y, int w, int h) {  // a mesma conta do gerador (Sprites.cpp)
        switch (div) {
            case "partido": return x >= w / 2;
            case "cortado": return y >= h / 2;
            case "esquartelado": return (x >= w / 2) != (y >= h / 2);
            case "banda": return Math.Abs(x - y * (float)w / h) <= w / 6f;
            case "chefe": return y < h * 3 / 10;
        }
        return false;
    }
    // Peças do brasão: o campo (cinza na arte) vira as máscaras a/b tingidas pelo jogo; o aro de metal fica na borda.
    // `cortarTopo`: fração de cima que sai (a trave do pano)
    public static void Heraldica(string arquivo, int coluna, int colunas, string pasta, string nome, int w, int h, float cortarTopo) {
        using (var orig = new Bitmap(arquivo)) {
            int W = orig.Width, H = orig.Height;
            var p = Ler(orig);
            var c = Caixa(p, W, new Rectangle(coluna * W / colunas, 0, W / colunas, H));
            int topo = (int)(c.Height * cortarTopo);
            c = Caixa(p, W, new Rectangle(c.X, c.Y + topo, c.Width, c.Height - topo));
            int[] q;
            using (var s = Reduzir(orig, c, w, h)) q = Ler(s);
            if (cortarTopo > 0)  // o pano é simétrico: a beirada direita copia a esquerda
                for (int y = 0; y < h; y++) for (int x = 0; x < w / 2; x++) q[y * w + w - 1 - x] = q[y * w + x];
            var campo = new bool[q.Length];
            for (int i = 0; i < q.Length; i++) {
                int mx = Math.Max(R(q[i]), Math.Max(G(q[i]), B(q[i]))), mn = Math.Min(R(q[i]), Math.Min(G(q[i]), B(q[i])));
                campo[i] = A(q[i]) > 128 && mx - mn < 26 && mx > 105;
            }
            // Buracos de um pixel no campo (rebites, sujeira) seguem os vizinhos
            for (int y = 1; y < h - 1; y++)
                for (int x = 1; x < w - 1; x++) {
                    int i = y * w + x, v = (campo[i - 1] ? 1 : 0) + (campo[i + 1] ? 1 : 0) + (campo[i - w] ? 1 : 0) + (campo[i + w] ? 1 : 0);
                    if (!campo[i] && v == 4) campo[i] = true;
                    if (campo[i] && v == 0) campo[i] = false;
                }
            int x0 = w, y0 = h, x1 = 0, y1 = 0, claro = 1;
            for (int i = 0; i < q.Length; i++) if (campo[i]) {
                x0 = Math.Min(x0, i % w); x1 = Math.Max(x1, i % w); y0 = Math.Min(y0, i / w); y1 = Math.Max(y1, i / w);
                claro = Math.Max(claro, Luz(q[i]));
            }
            var borda = new int[q.Length];
            for (int i = 0; i < q.Length; i++) borda[i] = !campo[i] && A(q[i]) > 110 ? q[i] | unchecked((int)0xFF000000) : 0;
            using (var f = Criar(borda, w, h)) Salvar(f, pasta + "\\" + nome + "_borda.png", false);
            foreach (var div in new[] { "pleno", "partido", "cortado", "esquartelado", "banda", "chefe" })
                foreach (var b in new[] { false, true }) {
                    var m = new int[q.Length];
                    for (int i = 0; i < q.Length; i++) {
                        if (!campo[i] || Segunda(div, i % w - x0, i / w - y0, x1 - x0 + 1, y1 - y0 + 1) != b) continue;
                        int v = Math.Min(255, Luz(q[i]) * 255 / claro);
                        m[i] = unchecked((int)0xFF000000) | v << 16 | v << 8 | v;
                    }
                    using (var f = Criar(m, w, h)) Salvar(f, pasta + "\\" + nome + "_" + div + (b ? "_b" : "_a") + ".png", false);
                }
        }
    }
}
