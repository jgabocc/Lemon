using System.Text;
using System.Text.Json;

namespace Lemon.Puente;

/// <summary>
/// Lo que se dice Lemon con el puente: una línea de JSON por mensaje, en las
/// dos direcciones. Nada de protocolos binarios ni de longitudes por delante:
/// así se puede mirar con los ojos cuando algo va mal.
/// </summary>
internal static class Salida
{
    private static readonly object s_candado = new();
    private static readonly JsonWriterOptions s_opciones = new() { Indented = false };

    private static Stream? s_cruda;

    /// <summary>
    /// La salida se escribe en bruto y en UTF-8, sin que la consola se meta a
    /// traducir nada por el camino.
    /// </summary>
    internal static void Preparar()
    {
        s_cruda = Console.OpenStandardOutput();
    }

    private static void Mandar(Action<Utf8JsonWriter> cuerpo)
    {
        var memoria = new MemoryStream(256);
        using (var escritor = new Utf8JsonWriter(memoria, s_opciones))
        {
            escritor.WriteStartObject();
            cuerpo(escritor);
            escritor.WriteEndObject();
        }
        memoria.WriteByte((byte)'\n');

        lock (s_candado)
        {
            var destino = s_cruda ?? Console.OpenStandardOutput();
            memoria.Position = 0;
            memoria.CopyTo(destino);
            destino.Flush();
        }
    }

    /// <summary>El puente está en pie y listo para recibir comandos.</summary>
    internal static void Listo(string version, string carpeta) => Mandar(w =>
    {
        w.WriteString("clase", "listo");
        w.WriteString("version", version);
        w.WriteString("carpeta", carpeta);
    });

    /// <summary>Una línea de cualquiera de los flujos.</summary>
    internal static void Linea(long id, string flujo, string texto) => Mandar(w =>
    {
        w.WriteString("clase", "linea");
        w.WriteNumber("id", id);
        w.WriteString("flujo", flujo);
        w.WriteString("texto", texto);
    });

    /// <summary>
    /// Una barra de progreso. `barra` la identifica, y `padre` dice de cuál
    /// cuelga: -1 si no cuelga de ninguna. Con `fin` la barra desaparece.
    /// </summary>
    internal static void Progreso(long id, int barra, int padre, string actividad,
                                  string estado, int porcentaje, int segundos, bool fin)
        => Mandar(w =>
    {
        w.WriteString("clase", "progreso");
        w.WriteNumber("id", id);
        w.WriteNumber("barra", barra);
        w.WriteNumber("padre", padre);
        w.WriteString("actividad", actividad);
        w.WriteString("estado", estado);
        w.WriteNumber("porcentaje", porcentaje);
        w.WriteNumber("segundos", segundos);
        w.WriteBoolean("fin", fin);
    });

    /// <summary>El comando terminó.</summary>
    internal static void Fin(long id, int codigo, long ms, bool cancelado) => Mandar(w =>
    {
        w.WriteString("clase", "fin");
        w.WriteNumber("id", id);
        w.WriteNumber("codigo", codigo);
        w.WriteNumber("ms", ms);
        w.WriteBoolean("cancelado", cancelado);
    });

    /// <summary>Dónde está la sesión ahora mismo, que puede cambiar con `cd`.</summary>
    internal static void Carpeta(string ruta) => Mandar(w =>
    {
        w.WriteString("clase", "carpeta");
        w.WriteString("ruta", ruta);
    });

    /// <summary>Algo se rompió por dentro y hay que decirlo sin jerga.</summary>
    internal static void Averia(string texto) => Mandar(w =>
    {
        w.WriteString("clase", "averia");
        w.WriteString("texto", texto);
    });

    internal static void Adios() => Mandar(w => w.WriteString("clase", "adios"));
}

/// <summary>Una orden que llega de Lemon.</summary>
internal sealed class Orden
{
    internal string Que { get; init; } = "";
    internal long Id { get; init; }
    internal string Texto { get; init; } = "";

    /// <summary>
    /// Lee una línea de JSON. Devuelve null si no se entiende: una línea suelta
    /// mal formada no puede tumbar el puente.
    /// </summary>
    internal static Orden? Leer(string linea)
    {
        if (string.IsNullOrWhiteSpace(linea)) return null;
        try
        {
            using var doc = JsonDocument.Parse(linea);
            var raiz = doc.RootElement;
            if (raiz.ValueKind != JsonValueKind.Object) return null;

            return new Orden
            {
                Que = raiz.TryGetProperty("orden", out var o) ? o.GetString() ?? "" : "",
                Id = raiz.TryGetProperty("id", out var i) && i.TryGetInt64(out var n) ? n : 0,
                Texto = raiz.TryGetProperty("texto", out var t) ? t.GetString() ?? "" : "",
            };
        }
        catch (JsonException)
        {
            return null;
        }
    }
}
