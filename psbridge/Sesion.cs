using System.Diagnostics;
using System.Management.Automation;
using System.Management.Automation.Runspaces;

namespace Lemon.Puente;

/// <summary>
/// La sesión: una sola, viva de principio a fin.
///
/// Ese es el motivo de que el puente exista. Un programa que arranca PowerShell
/// una vez por comando no puede recordar nada: `$x = 5` y luego `$x` darían
/// vacío. Aquí el espacio de trabajo se crea una vez y se reutiliza, así que
/// las variables, las funciones, los módulos importados y la carpeta actual
/// siguen ahí en el comando siguiente.
/// </summary>
internal sealed class Sesion : IDisposable
{
    private readonly InterfazLemon _ui = new();
    private readonly AnfitrionLemon _anfitrion;
    private readonly Runspace _espacio;

    private PowerShell? _enMarcha;
    private readonly object _candado = new();
    private long _idEnMarcha;
    private bool _cancelado;
    private bool _huboErrores;

    internal Sesion()
    {
        _anfitrion = new AnfitrionLemon(_ui);

        var estado = InitialSessionState.CreateDefault2();
        // Que un perfil del usuario cambie el comportamiento de Lemon sería una
        // sorpresa desagradable: se arranca limpio.
        estado.ExecutionPolicy = Microsoft.PowerShell.ExecutionPolicy.Bypass;

        _espacio = RunspaceFactory.CreateRunspace(_anfitrion, estado);
        _espacio.Open();
    }

    internal string Version =>
        _espacio.Version?.ToString() ?? "desconocida";

    /// <summary>Dónde está la sesión, que cambia cuando alguien hace `cd`.</summary>
    internal string Carpeta
    {
        get
        {
            try
            {
                return _espacio.SessionStateProxy.Path.CurrentLocation.Path;
            }
            catch (Exception)
            {
                return "";
            }
        }
    }

    /// <summary>
    /// Ejecuta y no vuelve hasta que termina. Todo lo que salga se va mandando
    /// por el camino, no al final: una descarga larga se ve avanzar.
    /// </summary>
    internal void Ejecutar(long id, string texto)
    {
        var reloj = Stopwatch.StartNew();
        _ui.IdActual = id;

        PowerShell ps;
        lock (_candado)
        {
            _cancelado = false;
            _idEnMarcha = id;
            ps = PowerShell.Create();
            ps.Runspace = _espacio;
            _enMarcha = ps;
        }

        try
        {
            // Out-String convierte los objetos en lo mismo que se vería en una
            // consola —tablas alineadas incluidas— y -Stream los suelta línea
            // a línea, para que se vean según llegan.
            ps.AddScript(texto, useLocalScope: false);
            ps.AddCommand("Out-String").AddParameter("Stream", true);

            var recogida = new PSDataCollection<PSObject>();
            recogida.DataAdded += (_, e) =>
            {
                foreach (var o in recogida.ReadAll())
                    Salida.Linea(id, "salida", o?.ToString() ?? "");
            };

            _huboErrores = false;
            ps.Streams.Error.DataAdded += (_, e) =>
            {
                foreach (var r in ps.Streams.Error.ReadAll())
                {
                    _huboErrores = true;
                    Salida.Linea(id, "error", TextoDeError(r));
                }
            };

            Escuchar(ps.Streams.Warning, id, "aviso", r => r.Message);
            Escuchar(ps.Streams.Verbose, id, "detalle", r => r.Message);
            Escuchar(ps.Streams.Debug, id, "depuracion", r => r.Message);

            // Del flujo de información no se escucha nada a propósito. Lo que
            // `Write-Host` o `Write-Information -InformationAction Continue`
            // enseñarían en una consola ya pasa por el anfitrión, y lo que una
            // consola no enseñaría tampoco tiene por qué verse aquí.

            // El progreso llega por el anfitrión, que es por donde pasa todo lo
            // que se dibujaría en una consola. Escucharlo también aquí pintaría
            // cada barra dos veces.

            ps.Invoke(null, recogida);

            _ui.Vaciar();
            Salida.Fin(id, CodigoDeSalida(), reloj.ElapsedMilliseconds, _cancelado);
        }
        catch (PipelineStoppedException)
        {
            _ui.Vaciar();
            Salida.Fin(id, 1, reloj.ElapsedMilliseconds, cancelado: true);
        }
        catch (RuntimeException ex)
        {
            _ui.Vaciar();
            Salida.Linea(id, "error", ex.Message);
            Salida.Fin(id, 1, reloj.ElapsedMilliseconds, _cancelado);
        }
        catch (Exception ex)
        {
            _ui.Vaciar();
            Salida.Linea(id, "error", ex.Message);
            Salida.Fin(id, 1, reloj.ElapsedMilliseconds, _cancelado);
        }
        finally
        {
            lock (_candado)
            {
                _enMarcha = null;
                _idEnMarcha = 0;
            }
            ps.Dispose();
            Salida.Carpeta(Carpeta);
        }
    }

    private static void Escuchar<T>(PSDataCollection<T> flujo, long id, string nombre,
                                    Func<T, string> comoTexto)
    {
        flujo.DataAdded += (_, e) =>
        {
            foreach (var r in flujo.ReadAll())
            {
                var texto = comoTexto(r);
                if (!string.IsNullOrEmpty(texto)) Salida.Linea(id, nombre, texto);
            }
        };
    }

    /// <summary>
    /// El mensaje de un error, con la línea donde pasó si se sabe. Sin la pila
    /// entera: quien lee esto quiere saber qué salió mal, no cómo está hecho
    /// PowerShell por dentro.
    /// </summary>
    private static string TextoDeError(ErrorRecord r)
    {
        var mensaje = r.Exception?.Message ?? r.ToString();
        var donde = r.InvocationInfo?.PositionMessage;
        if (string.IsNullOrWhiteSpace(donde)) return mensaje;
        return mensaje + "\n" + donde.Trim();
    }

    /// <summary>
    /// Qué devolvió. Los programas de fuera dejan su código en `$LASTEXITCODE`;
    /// los comandos de PowerShell solo dicen si fueron bien o mal.
    /// </summary>
    private int CodigoDeSalida()
    {
        if (_cancelado) return 1;
        // No se pregunta por `HadErrors`: los errores se van sacando de su
        // flujo según llegan, y al vaciarlo esa cuenta se queda a cero.
        if (_huboErrores) return 1;
        try
        {
            var ultimo = _espacio.SessionStateProxy.GetVariable("LASTEXITCODE");
            if (ultimo is int n) return n;
        }
        catch (Exception)
        {
            // Si ni eso se puede leer, se da por bueno.
        }
        return _anfitrion.UltimoCodigo;
    }

    /// <summary>Corta lo que esté corriendo. La sesión sigue viva.</summary>
    internal void Cancelar(long id)
    {
        lock (_candado)
        {
            if (_enMarcha is null) return;
            if (id != 0 && id != _idEnMarcha) return;
            _cancelado = true;
            try
            {
                _enMarcha.BeginStop(null, null);
            }
            catch (Exception)
            {
                // Puede haber terminado justo ahora. No pasa nada.
            }
        }
    }

    public void Dispose()
    {
        Cancelar(0);
        try
        {
            _espacio.Close();
            _espacio.Dispose();
        }
        catch (Exception)
        {
            // Al cerrar ya da igual.
        }
    }
}
