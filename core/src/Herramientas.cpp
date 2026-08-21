#include "lemon/Herramientas.h"

#include "lemon/Entrada.h"
#include "lemon/Textos.h"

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
     T(Txt::herramienta_microsoft_visualstudiocode),
     T(Txt::grupoHerramienta_editores)},
    {QStringLiteral("Microsoft.VisualStudio.2022.Community"),
     QStringLiteral("Visual Studio 2022"),
     T(Txt::herramienta_microsoft_visualstudio_2022_community),
     T(Txt::grupoHerramienta_editores)},
    {QStringLiteral("JetBrains.Toolbox"),
     QStringLiteral("JetBrains Toolbox"),
     T(Txt::herramienta_jetbrains_toolbox),
     T(Txt::grupoHerramienta_editores)},
    {QStringLiteral("Neovim.Neovim"),
     QStringLiteral("Neovim"),
     T(Txt::herramienta_neovim_neovim),
     T(Txt::grupoHerramienta_editores)},
    {QStringLiteral("Notepad++.Notepad++"),
     QStringLiteral("Notepad++"),
     T(Txt::herramienta_notepadpp_notepadpp),
     T(Txt::grupoHerramienta_editores)},
    // Control de versiones
    {QStringLiteral("Git.Git"),
     QStringLiteral("Git"),
     T(Txt::herramienta_git_git),
     T(Txt::grupoHerramienta_control_de_versiones)},
    {QStringLiteral("GitHub.cli"),
     QStringLiteral("GitHub CLI"),
     T(Txt::herramienta_github_cli),
     T(Txt::grupoHerramienta_control_de_versiones)},
    {QStringLiteral("GitHub.GitHubDesktop"),
     QStringLiteral("GitHub Desktop"),
     T(Txt::herramienta_github_githubdesktop),
     T(Txt::grupoHerramienta_control_de_versiones)},
    {QStringLiteral("Fork.Fork"),
     QStringLiteral("Fork"),
     T(Txt::herramienta_fork_fork),
     T(Txt::grupoHerramienta_control_de_versiones)},
    // Lenguajes
    {QStringLiteral("OpenJS.NodeJS.LTS"),
     QStringLiteral("Node.js"),
     T(Txt::herramienta_openjs_nodejs_lts),
     T(Txt::grupoHerramienta_lenguajes)},
    {QStringLiteral("Python.Python.3.13"),
     QStringLiteral("Python"),
     T(Txt::herramienta_python_python_3_13),
     T(Txt::grupoHerramienta_lenguajes)},
    {QStringLiteral("Microsoft.DotNet.SDK.9"),
     QStringLiteral(".NET"),
     T(Txt::herramienta_microsoft_dotnet_sdk_9),
     T(Txt::grupoHerramienta_lenguajes)},
    {QStringLiteral("Microsoft.OpenJDK.21"),
     QStringLiteral("Java"),
     T(Txt::herramienta_microsoft_openjdk_21),
     T(Txt::grupoHerramienta_lenguajes)},
    {QStringLiteral("GoLang.Go"),
     QStringLiteral("Go"),
     T(Txt::herramienta_golang_go),
     T(Txt::grupoHerramienta_lenguajes)},
    {QStringLiteral("Rustlang.Rustup"),
     QStringLiteral("Rust"),
     T(Txt::herramienta_rustlang_rustup),
     T(Txt::grupoHerramienta_lenguajes)},
    {QStringLiteral("Yarn.Yarn"),
     QStringLiteral("Yarn"),
     T(Txt::herramienta_yarn_yarn),
     T(Txt::grupoHerramienta_lenguajes)},
    {QStringLiteral("pnpm.pnpm"),
     QStringLiteral("pnpm"),
     T(Txt::herramienta_pnpm_pnpm),
     T(Txt::grupoHerramienta_lenguajes)},
    // Terminales
    {QStringLiteral("Microsoft.WindowsTerminal"),
     QStringLiteral("Windows Terminal"),
     T(Txt::herramienta_microsoft_windowsterminal),
     T(Txt::grupoHerramienta_terminales)},
    {QStringLiteral("Microsoft.PowerShell"),
     QStringLiteral("PowerShell 7"),
     T(Txt::herramienta_microsoft_powershell),
     T(Txt::grupoHerramienta_terminales)},
    {QStringLiteral("PuTTY.PuTTY"),
     QStringLiteral("PuTTY"),
     T(Txt::herramienta_putty_putty),
     T(Txt::grupoHerramienta_terminales)},
    {QStringLiteral("WinSCP.WinSCP"),
     QStringLiteral("WinSCP"),
     T(Txt::herramienta_winscp_winscp),
     T(Txt::grupoHerramienta_terminales)},
    // Bases de datos
    {QStringLiteral("DBeaver.DBeaver.Community"),
     QStringLiteral("DBeaver"),
     T(Txt::herramienta_dbeaver_dbeaver_community),
     T(Txt::grupoHerramienta_bases_de_datos)},
    {QStringLiteral("Microsoft.SQLServerManagementStudio"),
     QStringLiteral("SQL Server Management Studio"),
     T(Txt::herramienta_microsoft_sqlservermanagementstudio),
     T(Txt::grupoHerramienta_bases_de_datos)},
    {QStringLiteral("PostgreSQL.PostgreSQL.17"),
     QStringLiteral("PostgreSQL"),
     T(Txt::herramienta_postgresql_postgresql_17),
     T(Txt::grupoHerramienta_bases_de_datos)},
    // Nube y contenedores
    {QStringLiteral("Docker.DockerDesktop"),
     QStringLiteral("Docker Desktop"),
     T(Txt::herramienta_docker_dockerdesktop),
     T(Txt::grupoHerramienta_nube_y_contenedores)},
    {QStringLiteral("Kubernetes.kubectl"),
     QStringLiteral("kubectl"),
     T(Txt::herramienta_kubernetes_kubectl),
     T(Txt::grupoHerramienta_nube_y_contenedores)},
    {QStringLiteral("Hashicorp.Terraform"),
     QStringLiteral("Terraform"),
     T(Txt::herramienta_hashicorp_terraform),
     T(Txt::grupoHerramienta_nube_y_contenedores)},
    {QStringLiteral("Microsoft.AzureCLI"),
     QStringLiteral("Azure CLI"),
     T(Txt::herramienta_microsoft_azurecli),
     T(Txt::grupoHerramienta_nube_y_contenedores)},
    // Utilidades
    {QStringLiteral("Postman.Postman"),
     QStringLiteral("Postman"),
     T(Txt::herramienta_postman_postman),
     T(Txt::grupoHerramienta_utilidades)},
    {QStringLiteral("Insomnia.Insomnia"),
     QStringLiteral("Insomnia"),
     T(Txt::herramienta_insomnia_insomnia),
     T(Txt::grupoHerramienta_utilidades)},
    {QStringLiteral("Microsoft.PowerToys"),
     QStringLiteral("PowerToys"),
     T(Txt::herramienta_microsoft_powertoys),
     T(Txt::grupoHerramienta_utilidades)},
    {QStringLiteral("7zip.7zip"),
     QStringLiteral("7-Zip"),
     T(Txt::herramienta_7zip_7zip),
     T(Txt::grupoHerramienta_utilidades)},
    {QStringLiteral("Obsidian.Obsidian"),
     QStringLiteral("Obsidian"),
     T(Txt::herramienta_obsidian_obsidian),
     T(Txt::grupoHerramienta_utilidades)},
    {QStringLiteral("Figma.Figma"),
     QStringLiteral("Figma"),
     T(Txt::herramienta_figma_figma),
     T(Txt::grupoHerramienta_utilidades)},
    {QStringLiteral("Ollama.Ollama"),
     QStringLiteral("Ollama"),
     T(Txt::herramienta_ollama_ollama),
     T(Txt::grupoHerramienta_utilidades)},
    {QStringLiteral("Anthropic.Claude"),
     QStringLiteral("Claude"),
     T(Txt::herramienta_anthropic_claude),
     T(Txt::grupoHerramienta_utilidades)},
    {QStringLiteral("Google.Chrome"),
     QStringLiteral("Google Chrome"),
     T(Txt::herramienta_google_chrome),
     T(Txt::grupoHerramienta_utilidades)},
    {QStringLiteral("Mozilla.Firefox"),
     QStringLiteral("Firefox"),
     T(Txt::herramienta_mozilla_firefox),
     T(Txt::grupoHerramienta_utilidades)},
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
