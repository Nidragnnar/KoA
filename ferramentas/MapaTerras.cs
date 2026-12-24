// Desenha o fundo do mapa das Terras (1.34) com as peças do próprio jogo: chão, estradas, rio, árvores e casas em miniatura
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;

public static class MapaTerras {
    const int L = 688, A = 388;  // 344 x 194 unidades, 2 pixels cada
    static string arte;
    static readonly Dictionary<string, Bitmap> cache = new Dictionary<string, Bitmap>();
    static Bitmap Arte(string n) {
        Bitmap b;
        if (!cache.TryGetValue(n, out b)) using (var i = new Bitmap(arte + "\\" + n + ".png")) cache[n] = b = i.Clone(new Rectangle(0, 0, i.Width, i.Height), PixelFormat.Format32bppArgb);
        return b;
    }
    static double Acaso(int x, int y, int s) { unchecked { uint h = (uint)(x * 374761393 + y * 668265263 + s * 974711); h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xffff) / 65535.0; } }
    static double Ruido(double x, double y, int s) {
        int xi = (int)Math.Floor(x), yi = (int)Math.Floor(y); double fx = x - xi, fy = y - yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
        double a = Acaso(xi, yi, s) * (1 - fx) + Acaso(xi + 1, yi, s) * fx, b = Acaso(xi, yi + 1, s) * (1 - fx) + Acaso(xi + 1, yi + 1, s) * fx;
        return a * (1 - fy) + b * fy;
    }
    static double Nuvem(double x, double y, int s) { return Ruido(x / 40, y / 40, s) * 0.6 + Ruido(x / 14, y / 14, s + 1) * 0.3 + Ruido(x / 5, y / 5, s + 2) * 0.1; }
    // Os pontos de controle viram uma curva (em pixels)
    static List<PointF> Curva(double[] p) {
        var v = new List<PointF>(); int n = p.Length / 2;
        Func<int, PointF> q = i => { i = Math.Max(0, Math.Min(n - 1, i)); return new PointF((float)p[i * 2] * 2, (float)p[i * 2 + 1] * 2); };
        for (int i = 0; i < n - 1; i++)
            for (int k = 0; k < 24; k++) {
                float t = k / 24f, t2 = t * t, t3 = t2 * t; PointF a = q(i - 1), b = q(i), c = q(i + 1), d = q(i + 2);
                v.Add(new PointF(0.5f * (2 * b.X + (c.X - a.X) * t + (2 * a.X - 5 * b.X + 4 * c.X - d.X) * t2 + (3 * b.X - a.X - 3 * c.X + d.X) * t3),
                                 0.5f * (2 * b.Y + (c.Y - a.Y) * t + (2 * a.Y - 5 * b.Y + 4 * c.Y - d.Y) * t2 + (3 * b.Y - a.Y - 3 * c.Y + d.Y) * t3)));
            }
        v.Add(q(n - 1));
        return v;
    }
    static float[] Distancia(List<List<PointF>> linhas) {
        var d = new float[L * A]; for (int i = 0; i < d.Length; i++) d[i] = 1e9f;
        foreach (var l in linhas) foreach (var p in l)
            for (int y = Math.Max(0, (int)p.Y - 40); y < Math.Min(A, p.Y + 40); y++)
                for (int x = Math.Max(0, (int)p.X - 40); x < Math.Min(L, p.X + 40); x++) d[y * L + x] = Math.Min(d[y * L + x], (float)Math.Sqrt((p.X - x) * (p.X - x) + (p.Y - y) * (p.Y - y)));
        return d;
    }
    static Color Chao(string t, int x, int y) { return Arte(t + "_" + ((y / 32 % 4) * 4 + x / 32 % 4)).GetPixel(x % 32, y % 32); }
    static double Perto(PointF c, double rx, double ry, int x, int y) { double a = (x - c.X) / rx, b = (y - c.Y) / ry; return Math.Sqrt(a * a + b * b); }

    struct Peca { public string n; public float x, y, e; }

    public static void Desenhar(string pastaArte, string saida, string[] ids, double[] pos, double[][] estradas) {
        arte = pastaArte;
        var lugar = new Dictionary<string, PointF>();
        for (int i = 0; i < ids.Length; i++) lugar[ids[i]] = new PointF((float)pos[i * 2] * 2, (float)pos[i * 2 + 1] * 2);
        PointF valdren = lugar["valdren"], floresta = lugar["regiao:floresta"], pantano = lugar["regiao:pantano"], minas = lugar["regiao:minas"], cripta = lugar["marco:cripta"],
               torre = lugar["marco:torre"], pedra = lugar["aldeia:pedra_alta"], vau = lugar["aldeia:vau_cinzento"], ermo = lugar["aldeia:ermo_velas"],
               elfos = lugar["povo:elfos"], tribos = lugar["povo:tribos"], anoes = lugar["povo:anoes"], ordem = lugar["povo:ordem"], culto = lugar["povo:culto"];  // 1.39
        var ls = new List<List<PointF>>(); foreach (var e in estradas) ls.Add(Curva(e));
        var estrada = Distancia(ls);
        var rio = Distancia(new List<List<PointF>> { Curva(new double[] { vau.X / 2 - 22, -10, vau.X / 2 - 20, 30, vau.X / 2 - 14, 70, vau.X / 2 - 24, 110, vau.X / 2 - 40, 150, vau.X / 2 - 52, 210 }) });
        var lago = new PointF(vau.X - 96, A - 24);
        var bmp = new Bitmap(L, A, PixelFormat.Format32bppArgb);
        for (int y = 0; y < A; y++) for (int x = 0; x < L; x++) {
            double n = Nuvem(x, y, 7) - 0.5;
            string t = "terreno_0"; double luz = 1.0;
            if (Perto(pantano, 120, 62, x, y) + n * 0.9 < 1 || Perto(torre, 70, 44, x, y) + n * 0.9 < 1) t = "pantano_terreno_0";
            if (Perto(minas, 84, 58, x, y) + n * 1.1 < 1 || Perto(pedra, 74, 62, x, y) + n * 1.1 < 1) t = "terreno_1";
            if (Perto(cripta, 78, 56, x, y) + n * 1.0 < 1) t = "terreno_2";
            if (Perto(valdren, 78, 54, x, y) + n * 0.8 < 0.72) t = "terreno_1";
            if (Perto(anoes, 66, 46, x, y) + n * 1.1 < 1) t = "terreno_1";
            if (Perto(culto, 62, 44, x, y) + n * 1.1 < 1) t = "terreno_2";
            double neve = 1 - (Perto(tribos, 86, 50, x, y) + n * 1.3);  // o Vale do Lobo fica debaixo de neve
            double r = Math.Min(rio[y * L + x] - 9, (Perto(lago, 78, 40, x, y) - 1) * 40) + n * 9;
            if (r < 0) { t = "terreno_3"; luz = r > -3 ? 0.72 : 1.05; } else if (r < 4) luz = 0.78;
            double c = estrada[y * L + x] + n * 5;
            if (c < 5.5) { t = r < 2 ? "terreno_4" : "terreno_1"; luz = c > 3.8 ? 0.72 : 1.22; }
            Color k = Chao(t, x, y);
            if (neve > 0 && c >= 5.5 && r >= 4) { double q = Math.Min(1, neve * 5) * 0.86, l0 = 0.75 + (k.R + k.G + k.B) / 765.0 * 0.6; k = Color.FromArgb(Lim(k.R * (1 - q) + 214 * l0 * q), Lim(k.G * (1 - q) + 222 * l0 * q), Lim(k.B * (1 - q) + 236 * l0 * q)); }
            bmp.SetPixel(x, y, Color.FromArgb(255, Lim(k.R * luz), Lim(k.G * luz), Lim(k.B * luz)));
        }
        // As peças: a natureza espalhada (longe das estradas, da água e do meio dos lugares) e, por cima, as construções
        var ps = new List<Peca>();
        for (int gy = 0; gy < A + 20; gy += 13) for (int gx = -8; gx < L + 8; gx += 15) {
            int x = gx + (int)(Acaso(gx, gy, 1) * 13), y = gy + (int)(Acaso(gx, gy, 2) * 11); double s = Acaso(gx, gy, 3), q = Acaso(gx, gy, 4);
            int i = Math.Max(0, Math.Min(A - 1, y)) * L + Math.Max(0, Math.Min(L - 1, x));
            float copa = 1e9f; foreach (int sobe in new[] { 14, 28, 42 }) copa = Math.Min(copa, estrada[Math.Max(0, Math.Min(A - 1, y - sobe)) * L + Math.Max(0, Math.Min(L - 1, x))]);  // a copa não cobre a estrada
            if (estrada[i] < 13 || copa < 13 || rio[i] < 17 || Perto(lago, 92, 54, x, y) < 1) continue;
            bool livre = true; foreach (var kv in lugar) { var meio = new PointF(kv.Value.X, kv.Value.Y + 16); if (Perto(meio, kv.Key == "valdren" ? 74 : 46, kv.Key == "valdren" ? 66 : 46, x, y) < 1) livre = false; }
            if (!livre) continue;
            if (Perto(elfos, 84, 62, x, y) < 1) { if (s < 0.72) ps.Add(P(q < 0.5 ? "povo_elfos_arvore" : q < 0.8 ? "pinheiro_1" : "outono_0", x, y, 0.42f)); }
            else if (Perto(tribos, 84, 50, x, y) < 1) { if (s < 0.45) ps.Add(P(q < 0.7 ? "pinheiro_0" : "rocha_0", x, y, q < 0.7 ? 0.45f : 0.6f)); }
            else if (Perto(anoes, 72, 52, x, y) < 1) { if (s < 0.6) ps.Add(P("rocha_" + (int)(q * 1.99), x, y, 0.8f)); }
            else if (Perto(culto, 66, 48, x, y) < 1) { if (s < 0.55) ps.Add(P("arvore_morta_" + (int)(q * 2.99), x, y, 0.5f)); }
            else if (Perto(floresta, 150, 92, x, y) < 1) { if (s < 0.8) ps.Add(P(q < 0.42 ? "pinheiro_0" : q < 0.84 ? "pinheiro_1" : "outono_0", x, y, 0.5f)); }
            else if (Perto(pantano, 130, 74, x, y) < 1 || Perto(torre, 80, 56, x, y) < 1) { if (s < 0.5) ps.Add(P("pantano_arvore_morta_" + (int)(q * 2.99), x, y, 0.5f)); else if (s < 0.7) ps.Add(P("pantano_arbusto_" + (int)(q * 1.99), x, y, 0.6f)); }
            else if (Perto(minas, 94, 66, x, y) < 1 || Perto(pedra, 86, 72, x, y) < 1) { if (s < 0.55) ps.Add(P("rocha_" + (int)(q * 1.99), x, y, 0.8f)); else if (s < 0.68) ps.Add(P("pinheiro_0", x, y, 0.45f)); }
            else if (Perto(cripta, 90, 64, x, y) < 1) { if (s < 0.6) ps.Add(P("arvore_morta_" + (int)(q * 2.99), x, y, 0.5f)); }
            else if (s < 0.24) ps.Add(P(q < 0.4 ? "pinheiro_0" : q < 0.7 ? "pinheiro_1" : q < 0.85 ? "outono_0" : "arbusto_0", x, y, q < 0.85 ? 0.45f : 0.6f));
        }
        ps.Add(P("castelo_n2", valdren.X, valdren.Y + 6, 0.36f)); ps.Add(P("casa_n1", valdren.X - 46, valdren.Y + 26, 0.34f)); ps.Add(P("barraco_bram", valdren.X + 44, valdren.Y + 28, 0.34f)); ps.Add(P("moradia_n1", valdren.X + 8, valdren.Y + 34, 0.34f));
        ps.Add(P("barraco_oswin", vau.X - 14, vau.Y + 2, 0.4f)); ps.Add(P("barraco_tilda", vau.X + 20, vau.Y + 8, 0.4f)); ps.Add(P("barraco", vau.X + 4, vau.Y + 20, 0.36f));
        ps.Add(P("barraco_maelis", ermo.X - 16, ermo.Y + 4, 0.38f)); ps.Add(P("tumulo_0", ermo.X + 14, ermo.Y + 2, 0.6f)); ps.Add(P("barraco", ermo.X + 24, ermo.Y + 16, 0.34f));
        ps.Add(P("moradia_n2", pedra.X - 16, pedra.Y + 4, 0.36f)); ps.Add(P("barraco_bram", pedra.X + 20, pedra.Y + 10, 0.38f)); ps.Add(P("rocha_1", pedra.X + 2, pedra.Y + 20, 0.8f));
        ps.Add(P("rocha_0", minas.X - 18, minas.Y + 2, 1f)); ps.Add(P("rocha_1", minas.X + 16, minas.Y, 1f)); ps.Add(P("cristal", minas.X, minas.Y - 2, 0.8f)); ps.Add(P("cristal", minas.X + 8, minas.Y + 14, 0.6f)); ps.Add(P("cristal", minas.X - 10, minas.Y + 16, 0.6f));
        foreach (int k in new[] { -24, -8, 8, 24 }) ps.Add(P("tumulo_" + (k & 8) / 8, cripta.X + k, cripta.Y + (k * k == 64 ? 14 : 4), 0.7f)); ps.Add(P("arvore_morta_1", cripta.X, cripta.Y - 2, 0.6f));
        ps.Add(P("torre_n2", torre.X, torre.Y + 10, 0.42f));
        ps.Add(P("pantano_arvore_morta_1", pantano.X - 6, pantano.Y + 6, 0.62f)); ps.Add(P("pantano_rocha_0", pantano.X + 18, pantano.Y + 8, 0.7f));
        ps.Add(P("pinheiro_0", floresta.X - 14, floresta.Y - 14, 0.62f)); ps.Add(P("outono_0", floresta.X + 12, floresta.Y - 16, 0.6f)); 
        // 1.39: as terras dos povos vizinhos
        ps.Add(P("povo_elfos_salao", elfos.X, elfos.Y + 14, 0.36f)); ps.Add(P("povo_elfos_casa", elfos.X + 34, elfos.Y + 22, 0.32f)); ps.Add(P("povo_elfos_arvore", elfos.X - 34, elfos.Y + 22, 0.42f));
        ps.Add(P("povo_tribos_salao", tribos.X, tribos.Y + 10, 0.34f)); ps.Add(P("povo_tribos_tenda", tribos.X - 40, tribos.Y + 24, 0.32f)); ps.Add(P("povo_tribos_totem", tribos.X + 38, tribos.Y + 22, 0.42f));
        ps.Add(P("povo_anoes_portao", anoes.X, anoes.Y + 10, 0.36f)); ps.Add(P("povo_anoes_casa", anoes.X - 38, anoes.Y + 24, 0.3f)); ps.Add(P("povo_anoes_runa", anoes.X + 34, anoes.Y + 22, 0.42f));
        ps.Add(P("povo_ordem_torre", ordem.X, ordem.Y + 14, 0.4f)); ps.Add(P("povo_ordem_cristal", ordem.X + 30, ordem.Y + 22, 0.46f));
        ps.Add(P("povo_culto_santuario", culto.X, culto.Y + 12, 0.36f)); ps.Add(P("povo_culto_braseiro", culto.X - 32, culto.Y + 20, 0.5f)); ps.Add(P("povo_culto_braseiro", culto.X + 32, culto.Y + 20, 0.5f));
        ps.Sort((a, b) => a.y.CompareTo(b.y));
        using (var g = Graphics.FromImage(bmp)) {
            g.InterpolationMode = InterpolationMode.HighQualityBicubic; g.PixelOffsetMode = PixelOffsetMode.HighQuality; g.SmoothingMode = SmoothingMode.AntiAlias;
            using (var sombra = new SolidBrush(Color.FromArgb(70, 0, 0, 0)))
                foreach (var p in ps) {
                    Bitmap s = Arte(p.n); float w = s.Width * p.e, h = s.Height * p.e;
                    g.FillEllipse(sombra, p.x - w * 0.36f, p.y - 4, w * 0.72f, 7);
                    g.DrawImage(s, new RectangleF((float)Math.Round(p.x - w / 2), (float)Math.Round(p.y - h), w, h));
                }
        }
        // O tom de mapa antigo: um pouco menos de cor, quente, e as beiradas escuras e gastas
        for (int y = 0; y < A; y++) for (int x = 0; x < L; x++) {
            Color k = bmp.GetPixel(x, y); double c = k.R * 0.3 + k.G * 0.59 + k.B * 0.11;
            double beira = Math.Min(Math.Min(x, L - 1 - x), Math.Min(y, A - 1 - y)) + (Nuvem(x, y, 31) - 0.5) * 22, v = 0.35 + 0.65 * Math.Max(0, Math.Min(1, (beira + 4) / 34));
            Func<double, double, int> f = (o, tom) => Lim((o * 0.68 + c * 0.32) * tom * v * 1.12);
            bmp.SetPixel(x, y, Color.FromArgb(255, f(k.R, 1.08), f(k.G, 0.98), f(k.B, 0.82)));
        }
        bmp.Save(saida, ImageFormat.Png); bmp.Dispose();
    }
    static Peca P(string n, float x, float y, float e) { return new Peca { n = n, x = x, y = y, e = e }; }
    static int Lim(double v) { return v < 0 ? 0 : v > 255 ? 255 : (int)v; }
}