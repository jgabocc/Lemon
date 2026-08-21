#include "lemon/Herramientas.h"

#include "lemon/Entrada.h"

namespace lemon {

namespace {

// Las palabras con las que se piden. Sin jerga en ninguna de las dos: nadie
// tiene que saber cómo se llama por dentro el instalador de Windows.
//
// Van las dos a la vez, no la del idioma que esté puesto. Quien trabaja en
// inglés y tiene la ventana en español escribe «install» sin pensarlo, y al
// revés; que una de las dos no responda solo parecería un fallo.

const QList<Herramienta>& catalogo() {
    static const QList<Herramienta> kTodas = {
    // Editores
    {QStringLiteral("Microsoft.VisualStudioCode"),
     QStringLiteral("Visual Studio Code"),
     QString::fromUtf8("Editor de código, el más usado."),
     QStringLiteral("Editores")},
    {QStringLiteral("Microsoft.VisualStudio.2022.Community"),
     QStringLiteral("Visual Studio 2022"),
     QStringLiteral("El entorno completo de Microsoft."),
     QStringLiteral("Editores")},
    {QStringLiteral("JetBrains.Toolbox"),
     QStringLiteral("JetBrains Toolbox"),
     QString::fromUtf8("Instala y actualiza IntelliJ, Rider y compañía."),
     QStringLiteral("Editores")},
    {QStringLiteral("Neovim.Neovim"),
     QStringLiteral("Neovim"),
     QString::fromUtf8("Editor de teclado, sin ratón."),
     QStringLiteral("Editores")},
    {QStringLiteral("Notepad++.Notepad++"),
     QStringLiteral("Notepad++"),
     QString::fromUtf8("Un bloc de notas que entiende de código."),
     QStringLiteral("Editores")},
    // Control de versiones
    {QStringLiteral("Git.Git"),
     QStringLiteral("Git"),
     QString::fromUtf8("Lleva la historia de tu código."),
     QStringLiteral("Control de versiones")},
    {QStringLiteral("GitHub.cli"),
     QStringLiteral("GitHub CLI"),
     QString::fromUtf8("GitHub desde la línea de órdenes."),
     QStringLiteral("Control de versiones")},
    {QStringLiteral("GitHub.GitHubDesktop"),
     QStringLiteral("GitHub Desktop"),
     QString::fromUtf8("GitHub con ventanas, sin escribir órdenes."),
     QStringLiteral("Control de versiones")},
    {QStringLiteral("Fork.Fork"),
     QStringLiteral("Fork"),
     QStringLiteral("Ver ramas y cambios de un vistazo."),
     QStringLiteral("Control de versiones")},
    // Lenguajes
    {QStringLiteral("OpenJS.NodeJS.LTS"),
     QStringLiteral("Node.js"),
     QStringLiteral("JavaScript fuera del navegador."),
     QStringLiteral("Lenguajes")},
    {QStringLiteral("Python.Python.3.13"),
     QStringLiteral("Python"),
     QString::fromUtf8("El lenguaje y su intérprete."),
     QStringLiteral("Lenguajes")},
    {QStringLiteral("Microsoft.DotNet.SDK.9"),
     QStringLiteral(".NET"),
     QStringLiteral("Para compilar y ejecutar C#."),
     QStringLiteral("Lenguajes")},
    {QStringLiteral("Microsoft.OpenJDK.21"),
     QStringLiteral("Java"),
     QString::fromUtf8("La máquina de Java, de Microsoft."),
     QStringLiteral("Lenguajes")},
    {QStringLiteral("GoLang.Go"),
     QStringLiteral("Go"),
     QStringLiteral("El lenguaje de Google."),
     QStringLiteral("Lenguajes")},
    {QStringLiteral("Rustlang.Rustup"),
     QStringLiteral("Rust"),
     QStringLiteral("El lenguaje y sus herramientas."),
     QStringLiteral("Lenguajes")},
    {QStringLiteral("Yarn.Yarn"),
     QStringLiteral("Yarn"),
     QStringLiteral("Otra forma de traer paquetes de JavaScript."),
     QStringLiteral("Lenguajes")},
    {QStringLiteral("pnpm.pnpm"),
     QStringLiteral("pnpm"),
     QStringLiteral("Paquetes de JavaScript sin repetir descargas."),
     QStringLiteral("Lenguajes")},
    // Terminales
    {QStringLiteral("Microsoft.WindowsTerminal"),
     QStringLiteral("Windows Terminal"),
     QStringLiteral("La consola moderna de Windows."),
     QStringLiteral("Terminales")},
    {QStringLiteral("Microsoft.PowerShell"),
     QStringLiteral("PowerShell 7"),
     QString::fromUtf8("La versión nueva, aparte de la del sistema."),
     QStringLiteral("Terminales")},
    {QStringLiteral("PuTTY.PuTTY"),
     QStringLiteral("PuTTY"),
     QString::fromUtf8("Conectarse a otra máquina por SSH."),
     QStringLiteral("Terminales")},
    {QStringLiteral("WinSCP.WinSCP"),
     QStringLiteral("WinSCP"),
     QString::fromUtf8("Copiar archivos a otra máquina."),
     QStringLiteral("Terminales")},
    // Bases de datos
    {QStringLiteral("DBeaver.DBeaver.Community"),
     QStringLiteral("DBeaver"),
     QStringLiteral("Mirar y consultar cualquier base de datos."),
     QStringLiteral("Bases de datos")},
    {QStringLiteral("Microsoft.SQLServerManagementStudio"),
     QStringLiteral("SQL Server Management Studio"),
     QStringLiteral("Lo de siempre para SQL Server."),
     QStringLiteral("Bases de datos")},
    {QStringLiteral("PostgreSQL.PostgreSQL.17"),
     QStringLiteral("PostgreSQL"),
     QStringLiteral("La base de datos, en tu propio equipo."),
     QStringLiteral("Bases de datos")},
    // Nube y contenedores
    {QStringLiteral("Docker.DockerDesktop"),
     QStringLiteral("Docker Desktop"),
     QStringLiteral("Contenedores en tu equipo."),
     QStringLiteral("Nube y contenedores")},
    {QStringLiteral("Kubernetes.kubectl"),
     QStringLiteral("kubectl"),
     QString::fromUtf8("Mandar sobre un grupo de máquinas."),
     QStringLiteral("Nube y contenedores")},
    {QStringLiteral("Hashicorp.Terraform"),
     QStringLiteral("Terraform"),
     QString::fromUtf8("Levantar infraestructura escribiéndola."),
     QStringLiteral("Nube y contenedores")},
    {QStringLiteral("Microsoft.AzureCLI"),
     QStringLiteral("Azure CLI"),
     QString::fromUtf8("Azure desde la línea de órdenes."),
     QStringLiteral("Nube y contenedores")},
    // Utilidades
    {QStringLiteral("Postman.Postman"),
     QStringLiteral("Postman"),
     QStringLiteral("Probar servicios web a mano."),
     QStringLiteral("Utilidades")},
    {QStringLiteral("Insomnia.Insomnia"),
     QStringLiteral("Insomnia"),
     QString::fromUtf8("Probar servicios web, más ligero."),
     QStringLiteral("Utilidades")},
    {QStringLiteral("Microsoft.PowerToys"),
     QStringLiteral("PowerToys"),
     QStringLiteral("Los extras de Windows que Microsoft no incluye."),
     QStringLiteral("Utilidades")},
    {QStringLiteral("7zip.7zip"),
     QStringLiteral("7-Zip"),
     QStringLiteral("Comprimir y abrir casi cualquier cosa."),
     QStringLiteral("Utilidades")},
    {QStringLiteral("Obsidian.Obsidian"),
     QStringLiteral("Obsidian"),
     QString::fromUtf8("Notas enlazadas entre sí."),
     QStringLiteral("Utilidades")},
    {QStringLiteral("Figma.Figma"),
     QStringLiteral("Figma"),
     QString::fromUtf8("Diseño de interfaces."),
     QStringLiteral("Utilidades")},
    {QStringLiteral("Ollama.Ollama"),
     QStringLiteral("Ollama"),
     QStringLiteral("Modelos de lenguaje en tu propio equipo."),
     QStringLiteral("Utilidades")},
    {QStringLiteral("Anthropic.Claude"),
     QStringLiteral("Claude"),
     QString::fromUtf8("Claude, en su propia aplicación."),
     QStringLiteral("Utilidades")},
    {QStringLiteral("Google.Chrome"),
     QStringLiteral("Google Chrome"),
     QStringLiteral("El navegador de Google."),
     QStringLiteral("Utilidades")},
    {QStringLiteral("Mozilla.Firefox"),
     QStringLiteral("Firefox"),
     QStringLiteral("El navegador de Mozilla."),
     QStringLiteral("Utilidades")},
    };
    return kTodas;
}

}  // namespace

const QList<Herramienta>& herramientas() { return catalogo(); }

QStringList palabrasDeInstalar() {
    return {QStringLiteral("install"), QStringLiteral("instalar")};
}

bool pideInstalar(const QString& texto, QString* restoFuera) {
    const QString limpio = texto.trimmed();
    const QString plegado = plegar(limpio);

    for (const QString& palabra : palabrasDeInstalar()) {
        if (plegado == palabra) {
            if (restoFuera) restoFuera->clear();
            return true;
        }
        // Con algo detrás hace falta el espacio: "instalarme" no pide nada.
        const QString conEspacio = palabra + QLatin1Char(' ');
        if (!plegado.startsWith(conEspacio)) continue;
        if (restoFuera) *restoFuera = limpio.mid(conEspacio.size()).trimmed();
        return true;
    }
    return false;
}

QList<Herramienta> buscarHerramientas(const QString& texto, int limite) {
    const QString aguja = plegar(texto.trimmed());
    QList<Herramienta> salen;
    for (const Herramienta& h : catalogo()) {
        if (!aguja.isEmpty() && !plegar(h.nombre).contains(aguja)
            && !plegar(h.id).contains(aguja) && !plegar(h.grupo).contains(aguja))
            continue;
        salen.append(h);
        if (limite > 0 && salen.size() >= limite) break;
    }
    return salen;
}

}  // namespace lemon
