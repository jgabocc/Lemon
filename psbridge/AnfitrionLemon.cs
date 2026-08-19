using System.Globalization;
using System.Management.Automation;
using System.Management.Automation.Host;
using System.Text;

namespace Lemon.Puente;

/// <summary>
/// El anfitrión: quien hace de consola para PowerShell.
///
/// No hay consola de verdad, así que todo lo que un programa escribiría en la
/// pantalla acaba aquí y sale convertido en mensajes para Lemon. Tampoco hay
/// nadie a quien preguntar: las preguntas interactivas se rechazan en vez de
/// dejar la sesión colgada esperando una respuesta que no va a llegar.
/// </summary>
internal sealed class AnfitrionLemon : PSHost
{
    private readonly Guid _id = Guid.NewGuid();
    private readonly InterfazLemon _ui;

    internal AnfitrionLemon(InterfazLemon ui) => _ui = ui;

    public override string Name => "Lemon";
    public override Version Version => new(1, 0, 0, 0);
    public override Guid InstanceId => _id;
    public override PSHostUserInterface UI => _ui;

    public override CultureInfo CurrentCulture => CultureInfo.CurrentCulture;
    public override CultureInfo CurrentUICulture => CultureInfo.CurrentUICulture;

    /// <summary>Lo que devolvió `exit`, para poder contarlo.</summary>
    internal int UltimoCodigo { get; private set; }

    public override void SetShouldExit(int codigo) => UltimoCodigo = codigo;

    // Lemon no abre indicadores anidados: no hay dónde enseñarlos.
    public override void EnterNestedPrompt() =>
        throw new NotSupportedException("Aquí no se pueden abrir preguntas anidadas.");

    public override void ExitNestedPrompt() =>
        throw new NotSupportedException("Aquí no se pueden abrir preguntas anidadas.");

    public override void NotifyBeginApplication() { }
    public override void NotifyEndApplication() { }
}

/// <summary>
/// La cara visible del anfitrión. Todo lo que se escriba se junta por líneas y
/// se manda a Lemon.
/// </summary>
internal sealed class InterfazLemon : PSHostUserInterface
{
    private readonly PantallaLemon _pantalla = new();
    private readonly StringBuilder _aMedias = new();

    /// <summary>De qué comando es lo que se está escribiendo ahora mismo.</summary>
    internal long IdActual { get; set; }

    public override PSHostRawUserInterface RawUI => _pantalla;

    // ── escribir ────────────────────────────────────────────────────────────

    public override void Write(string value) => Acumular(value);

    public override void Write(ConsoleColor foregroundColor, ConsoleColor backgroundColor,
                               string value) => Acumular(value);

    public override void WriteLine(string value)
    {
        Acumular(value);
        Acumular("\n");
    }

    // Los errores, avisos, detalles y depuraciones llegan por sus flujos, con
    // más información de la que traen aquí —de qué línea salió el error, por
    // ejemplo—. Si además se mandaran desde aquí, se verían dos veces.
    public override void WriteErrorLine(string value) { }
    public override void WriteWarningLine(string value) { }
    public override void WriteVerboseLine(string value) { }
    public override void WriteDebugLine(string value) { }

    public override void WriteProgress(long sourceId, ProgressRecord record)
    {
        Vaciar();
        Salida.Progreso(
            IdActual,
            record.ActivityId,
            record.ParentActivityId,
            record.Activity ?? "",
            record.StatusDescription ?? "",
            record.PercentComplete,
            record.SecondsRemaining,
            record.RecordType == ProgressRecordType.Completed);
    }

    /// <summary>
    /// Va guardando lo que llega y lo suelta por líneas completas.
    ///
    /// Un retorno de carro suelto no es un salto de línea: es un programa
    /// reescribiendo encima de lo que acaba de poner, que es como dibujan su
    /// progreso `curl`, `winget` o `git`. Cada trozo se manda aparte para que
    /// Lemon pueda reconocerlo y convertirlo en una barra.
    /// </summary>
    private void Acumular(string? texto)
    {
        if (string.IsNullOrEmpty(texto)) return;

        foreach (char c in texto)
        {
            if (c == '\n')
            {
                Soltar("salida", _aMedias.ToString());
                _aMedias.Clear();
            }
            else if (c == '\r')
            {
                if (_aMedias.Length > 0)
                {
                    Soltar("reescrito", _aMedias.ToString());
                    _aMedias.Clear();
                }
            }
            else
            {
                _aMedias.Append(c);
            }
        }
    }

    /// <summary>Suelta lo que quede a medias. Se llama al acabar el comando.</summary>
    internal void Vaciar()
    {
        if (_aMedias.Length == 0) return;
        Soltar("salida", _aMedias.ToString());
        _aMedias.Clear();
    }

    private void Soltar(string flujo, string texto) => Salida.Linea(IdActual, flujo, texto);

    // ── preguntar ───────────────────────────────────────────────────────────
    //
    // Aquí no hay nadie escuchando. Devolver lo vacío en vez de esperar es la
    // diferencia entre un comando que falla y una sesión colgada para siempre.

    public override string ReadLine() => string.Empty;

    public override System.Security.SecureString ReadLineAsSecureString() => new();

    public override Dictionary<string, PSObject> Prompt(string caption, string message,
        System.Collections.ObjectModel.Collection<FieldDescription> descriptions)
    {
        Soltar("aviso", "Este comando pide algo por teclado, y aquí no se puede contestar.");
        return new Dictionary<string, PSObject>();
    }

    public override int PromptForChoice(string caption, string message,
        System.Collections.ObjectModel.Collection<ChoiceDescription> choices,
        int defaultChoice) => defaultChoice;

    public override PSCredential PromptForCredential(string caption, string message,
        string userName, string targetName) =>
        throw new NotSupportedException("Aquí no se pueden pedir credenciales.");

    public override PSCredential PromptForCredential(string caption, string message,
        string userName, string targetName, PSCredentialTypes allowedCredentialTypes,
        PSCredentialUIOptions options) =>
        throw new NotSupportedException("Aquí no se pueden pedir credenciales.");
}

/// <summary>
/// La pantalla de mentira. PowerShell pregunta cuánto mide la consola para
/// saber dónde cortar las tablas; se le da un ancho generoso y fijo, porque el
/// que manda de verdad es el ancho del panel de Lemon.
/// </summary>
internal sealed class PantallaLemon : PSHostRawUserInterface
{
    private Size _ventana = new(120, 60);

    public override ConsoleColor ForegroundColor { get; set; } = ConsoleColor.Gray;
    public override ConsoleColor BackgroundColor { get; set; } = ConsoleColor.Black;
    public override Coordinates CursorPosition { get; set; }
    public override Coordinates WindowPosition { get; set; }
    public override int CursorSize { get; set; } = 1;
    public override string WindowTitle { get; set; } = "Lemon";

    public override Size BufferSize
    {
        get => _ventana;
        set => _ventana = value;
    }

    public override Size WindowSize
    {
        get => _ventana;
        set => _ventana = value;
    }

    public override Size MaxWindowSize => _ventana;
    public override Size MaxPhysicalWindowSize => _ventana;

    public override bool KeyAvailable => false;

    public override KeyInfo ReadKey(ReadKeyOptions options) => default;

    public override void FlushInputBuffer() { }

    public override void SetBufferContents(Coordinates origin, BufferCell[,] contents) { }
    public override void SetBufferContents(Rectangle rectangle, BufferCell fill) { }

    public override BufferCell[,] GetBufferContents(Rectangle rectangle) =>
        new BufferCell[0, 0];

    public override void ScrollBufferContents(Rectangle source, Coordinates destination,
                                              Rectangle clip, BufferCell fill) { }
}
