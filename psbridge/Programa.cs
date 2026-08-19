using System.Text;

namespace Lemon.Puente;

/// <summary>
/// El puente de comandos de Lemon.
///
/// Lee órdenes por la entrada estándar, una línea de JSON cada una, y contesta
/// por la salida estándar del mismo modo. Los comandos se ejecutan de uno en
/// uno, en su propio hilo, para que "cancelar" pueda llegar mientras uno está
/// corriendo.
/// </summary>
internal static class Programa
{
    private static Sesion? s_sesion;
    private static readonly AutoResetEvent s_hayTrabajo = new(false);
    private static readonly Queue<Orden> s_cola = new();
    private static volatile bool s_seAcaba;

    private static int Main(string[] argumentos)
    {
        Console.InputEncoding = new UTF8Encoding(false);
        Salida.Preparar();

        if (argumentos.Length > 0 && argumentos[0] == "--version")
        {
            Console.Error.WriteLine("lemon-psbridge 1.0");
            return 0;
        }

        try
        {
            s_sesion = new Sesion();
        }
        catch (Exception ex)
        {
            Salida.Averia("No se pudo abrir la sesión de comandos: " + ex.Message);
            return 1;
        }

        Salida.Listo(s_sesion.Version, s_sesion.Carpeta);

        // Los comandos van en su propio hilo. El principal se queda leyendo, y
        // así una cancelación llega aunque haya algo corriendo.
        var obrero = new Thread(Trabajar) { IsBackground = true, Name = "comandos" };
        obrero.Start();

        using (var entrada = new StreamReader(Console.OpenStandardInput(),
                                              new UTF8Encoding(false)))
        {
            string? linea;
            while (!s_seAcaba && (linea = entrada.ReadLine()) is not null)
            {
                var orden = Orden.Leer(linea);
                if (orden is null) continue;

                switch (orden.Que)
                {
                    case "ejecutar":
                        lock (s_cola) s_cola.Enqueue(orden);
                        s_hayTrabajo.Set();
                        break;

                    case "cancelar":
                        s_sesion.Cancelar(orden.Id);
                        break;

                    case "salir":
                        s_seAcaba = true;
                        s_sesion.Cancelar(0);
                        s_hayTrabajo.Set();
                        break;
                }
            }
        }

        s_seAcaba = true;
        s_hayTrabajo.Set();
        obrero.Join(TimeSpan.FromSeconds(5));

        s_sesion.Dispose();
        Salida.Adios();
        return 0;
    }

    private static void Trabajar()
    {
        while (true)
        {
            s_hayTrabajo.WaitOne();
            if (s_seAcaba) return;

            while (true)
            {
                Orden? orden;
                lock (s_cola)
                {
                    if (s_cola.Count == 0) break;
                    orden = s_cola.Dequeue();
                }
                if (s_seAcaba) return;

                try
                {
                    s_sesion!.Ejecutar(orden.Id, orden.Texto);
                }
                catch (Exception ex)
                {
                    // Pase lo que pase, quien preguntó tiene que recibir un
                    // final: si no, Lemon se queda esperando para siempre.
                    Salida.Linea(orden.Id, "error", ex.Message);
                    Salida.Fin(orden.Id, 1, 0, cancelado: false);
                }
            }
        }
    }
}
