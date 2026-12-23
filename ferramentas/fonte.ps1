# Gera Assets\UI\fonte.png e fonte.json a partir da Jersey 10 (arte_fonte\fontes\jersey10, licença OFL)
# A letra foi desenhada numa grade de 75 unidades: cada quadrado da grade vira 1 pixel da tela interna (meia unidade), sem borrar
# Uso: .\ferramentas\fonte.ps1    (só é preciso rodar de novo se a lista de letras mudar)
Set-Location (Split-Path $PSScriptRoot)
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System; using System.Drawing; using System.Drawing.Drawing2D; using System.Drawing.Text; using System.Drawing.Imaging;
public static class Fonte {
    public static int[] Gerar(string ttf, string png, string letras, int grade, int cl, int ca, int colunas, int baseLinha) {
        var col = new PrivateFontCollection(); col.AddFontFile(ttf);
        var fam = col.Families[0]; float em = fam.GetEmHeight(FontStyle.Regular), subida = fam.GetCellAscent(FontStyle.Regular);
        var fmt = new StringFormat(StringFormat.GenericTypographic); fmt.FormatFlags |= StringFormatFlags.MeasureTrailingSpaces;
        var larg = new int[letras.Length];
        using (var img = new Bitmap(colunas * cl, (letras.Length + colunas - 1) / colunas * ca, PixelFormat.Format32bppArgb))
        using (var medir = Graphics.FromImage(img)) using (var f = new Font(fam, em, FontStyle.Regular, GraphicsUnit.Pixel)) {
            medir.TextRenderingHint = TextRenderingHint.AntiAlias;
            for (int k = 0; k < letras.Length; ++k) {
                string s = letras[k].ToString();
                larg[k] = Math.Max(1, (int)Math.Round(medir.MeasureString(s, f, 100000, fmt).Width / grade));
                using (var p = new GraphicsPath()) {
                    p.AddString(s, fam, 0, em, new PointF(0, 0), fmt);
                    for (int y = 0; y < ca; ++y) for (int x = 0; x < cl; ++x)
                        if (p.IsVisible((x + 0.5f) * grade, subida + (y - baseLinha + 0.5f) * grade)) img.SetPixel(k % colunas * cl + x, k / colunas * ca + y, Color.White);
                }
            }
            img.Save(png, ImageFormat.Png);
        }
        return larg;
    }
}
"@
$letras = -join (32..126 | ForEach-Object { [char]$_ }) + "ÁÂÃÀÇÉÊÍÓÔÕÚáâãàçéêíóôõúü—º–×ª·"
$larguras = [Fonte]::Gerar("$PWD\arte_fonte\fontes\jersey10\Jersey10-Regular.ttf", "$PWD\Assets\UI\fonte.png", $letras, 75, 16, 20, 16, 15)
$json = [ordered]@{ celula = @(16, 20); colunas = 16; base = 15; letras = $letras; larguras = $larguras } | ConvertTo-Json -Compress
[IO.File]::WriteAllText("$PWD\Assets\UI\fonte.json", $json, (New-Object Text.UTF8Encoding $false))
"fonte: $($letras.Length) letras, larguras de $(($larguras | Measure-Object -Minimum).Minimum) a $(($larguras | Measure-Object -Maximum).Maximum)"