#include "ReporteDePruebas.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSysInfo>
#include <QTextStream>

#include <algorithm>

namespace lemon {

namespace {

// La paleta de Lemon. Es lo primero que ve un cliente.
//
// Va escrita aquí y no leída del tema en marcha: un reporte tiene que verse
// igual dentro de un año, con el tema que sea, y abierto en otra máquina.
const char* const kEstilo = R"(
:root{
  --panel:#0D130C; --vidrio:rgba(13,19,12,.88);
  --texto:#ECF3DF; --suave:#9CAB8C; --tenue:#6B7A5F;
  --membrana:rgba(236,243,223,.085); --filo:rgba(169,220,75,.18);
  --corteza:#23481A; --cascara:#6FAE2F; --brote:#A9DC4B;
  --pulpa:#F5D64E; --peligro:#E2603F;
}
*{box-sizing:border-box}
body{margin:0;background:var(--panel);color:var(--texto);
  font:14px/1.55 "Segoe UI Variable","Segoe UI",system-ui,sans-serif}
code,.dato{font-family:"Cascadia Mono",Consolas,monospace}
.hoja{max-width:960px;margin:0 auto;padding:32px 24px 64px}

h1{font-size:26px;margin:0 0 4px;font-weight:600}
h1 .gota{color:var(--pulpa)}
.cabecera{border-bottom:1px solid var(--membrana);padding-bottom:20px;margin-bottom:28px}
.cifras{display:flex;gap:28px;flex-wrap:wrap;margin-top:14px}
.cifra .n{font-size:24px;font-weight:600;display:block;line-height:1.1}
.cifra .q{font-size:11px;color:var(--tenue);text-transform:uppercase;
  letter-spacing:.14em}
.bien{color:var(--brote)} .mal{color:var(--peligro)}

.caso{border:1px solid var(--filo);border-radius:12px;margin-bottom:12px;
  background:var(--vidrio);overflow:hidden}
.caso.fallo{border-color:rgba(226,96,63,.45)}
.caso>summary{cursor:pointer;padding:14px 18px;display:flex;align-items:center;
  gap:12px;list-style:none;font-weight:500}
.caso>summary::-webkit-details-marker{display:none}
.caso>summary:hover{background:rgba(236,243,223,.055)}
.marca{width:20px;text-align:center;font-size:15px}
.caso .tiempo{margin-left:auto;color:var(--tenue);font-size:12px}

.pasos{border-top:1px solid var(--membrana)}
.paso{display:grid;grid-template-columns:20px 92px 1fr 70px;gap:10px;
  padding:8px 18px;align-items:baseline;border-bottom:1px solid var(--membrana)}
.paso:last-child{border-bottom:none}
.paso .verbo{color:var(--cascara);font-size:12px}
.paso .valor{color:var(--suave);word-break:break-word}
.paso .ms{color:var(--tenue);font-size:11px;text-align:right}
.paso.fallo{background:rgba(226,96,63,.08)}

.porque{margin:2px 18px 14px;padding:12px 14px;border-radius:9px;
  background:rgba(226,96,63,.10);border:1px solid rgba(226,96,63,.35);
  color:#F3B9A8}
.porque b{color:var(--texto)}

.antesydespues{display:flex;gap:14px;padding:0 18px 18px;flex-wrap:wrap}
.foto{flex:1 1 340px;min-width:0}
.foto span{display:block;font-size:11px;color:var(--tenue);
  text-transform:uppercase;letter-spacing:.14em;margin-bottom:6px}
.foto img{width:100%;border-radius:9px;border:1px solid var(--membrana);
  display:block;background:#000}

.nada{color:var(--tenue);padding:28px 0}
.pie{margin-top:36px;padding-top:18px;border-top:1px solid var(--membrana);
  color:var(--tenue);font-size:12px}
a{color:var(--brote)}
@media (prefers-color-scheme:light){
  :root{--panel:#FBFDF2;--vidrio:rgba(252,253,244,.92);--texto:#16210F;
    --suave:#5C6A50;--tenue:#8B9880;--membrana:rgba(22,33,15,.10);
    --filo:rgba(111,174,47,.35);--brote:#4E8C24;--pulpa:#C79A16}
}
)";

QString escapar(const QString& texto) {
    QString t = texto;
    t.replace(QLatin1Char('&'), QLatin1String("&amp;"));
    t.replace(QLatin1Char('<'), QLatin1String("&lt;"));
    t.replace(QLatin1Char('>'), QLatin1String("&gt;"));
    t.replace(QLatin1Char('"'), QLatin1String("&quot;"));
    return t;
}

// La ruta de una captura, relativa al reporte: así la carpeta entera se puede
// mover o mandar comprimida y los enlaces siguen valiendo.
QString relativa(const QString& carpeta, const QString& archivo) {
    if (archivo.isEmpty()) return {};
    return QDir(carpeta).relativeFilePath(archivo);
}

QString comoDuracion(qint64 ms) {
    if (ms < 1000) return QStringLiteral("%1 ms").arg(ms);
    return QStringLiteral("%1,%2 s").arg(ms / 1000).arg((ms % 1000) / 100);
}

}  // namespace

int Ejecucion::malos() const {
    int n = 0;
    for (const CasoHecho& c : casos)
        if (!c.bien) ++n;
    return n;
}

qint64 Ejecucion::ms() const {
    qint64 total = 0;
    for (const CasoHecho& c : casos) total += c.ms;
    return total;
}

// ── el reporte ──────────────────────────────────────────────────────────────

bool ReporteDePruebas::escribir(const QString& carpeta, const Ejecucion& ejecucion,
                                QString* porque) {
    QDir().mkpath(carpeta);

    QFile f(QDir(carpeta).filePath(QStringLiteral("index.html")));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (porque)
            *porque = QStringLiteral("no se pudo escribir en %1").arg(carpeta);
        return false;
    }

    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);

    const int malos = ejecucion.malos();

    out << "<!doctype html>\n<html lang=\"es\">\n<head>\n"
        << "<meta charset=\"utf-8\">\n"
        << "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
        << "<title>Lemon · pruebas de la interfaz</title>\n"
        << "<style>" << kEstilo << "</style>\n</head>\n<body>\n<div class=\"hoja\">\n";

    // ── la cabecera ─────────────────────────────────────────────────────
    out << "<div class=\"cabecera\">\n<h1>Lemon <span class=\"gota\">·</span> "
        << "pruebas de la interfaz</h1>\n"
        << "<div class=\"dato\" style=\"color:var(--tenue);font-size:12px\">"
        << escapar(ejecucion.cuando) << " · " << escapar(ejecucion.equipo)
        << " · Lemon " << escapar(ejecucion.version) << "</div>\n"
        << "<div class=\"cifras\">"
        << "<div class=\"cifra\"><span class=\"n\">" << ejecucion.cuantos()
        << "</span><span class=\"q\">casos</span></div>"
        << "<div class=\"cifra\"><span class=\"n bien\">"
        << ejecucion.cuantos() - malos
        << "</span><span class=\"q\">pasaron</span></div>"
        << "<div class=\"cifra\"><span class=\"n " << (malos ? "mal" : "")
        << "\">" << malos << "</span><span class=\"q\">con fallo</span></div>"
        << "<div class=\"cifra\"><span class=\"n\">" << comoDuracion(ejecucion.ms())
        << "</span><span class=\"q\">tardó</span></div>"
        << "</div>\n</div>\n";

    // ── los fallos primero ──────────────────────────────────────────────
    //
    // Nadie abre esto para leer lo que salió bien.
    QList<CasoHecho> ordenados = ejecucion.casos;
    std::stable_sort(ordenados.begin(), ordenados.end(),
                     [](const CasoHecho& a, const CasoHecho& b) {
                         return !a.bien && b.bien;
                     });

    if (ordenados.isEmpty())
        out << "<p class=\"nada\">No se corrió ningún caso.</p>\n";

    for (const CasoHecho& c : ordenados) {
        // Un caso plegado por defecto; el que falla, abierto: es el que se
        // viene a mirar.
        out << "<details class=\"caso" << (c.bien ? "" : " fallo") << "\""
            << (c.bien ? "" : " open") << ">\n<summary>"
            << "<span class=\"marca " << (c.bien ? "bien\">✓" : "mal\">✗")
            << "</span><span>" << escapar(c.nombre) << "</span>"
            << "<span class=\"tiempo\">" << comoDuracion(c.ms) << "</span>"
            << "</summary>\n<div class=\"pasos\">\n";

        for (const PasoHecho& p : c.pasos) {
            out << "<div class=\"paso" << (p.bien ? "" : " fallo") << "\">"
                << "<span class=\"marca " << (p.bien ? "bien\">✓" : "mal\">✗")
                << "</span>"
                << "<span class=\"verbo dato\">" << escapar(p.paso.verbo) << "</span>"
                << "<span class=\"valor dato\">" << escapar(p.paso.valor);
            if (!p.leido.isEmpty())
                out << " <span style=\"color:var(--pulpa)\">→ "
                    << escapar(p.leido) << "</span>";
            out << "</span><span class=\"ms\">" << p.ms << " ms</span></div>\n";
        }
        out << "</div>\n";

        // Un fallo enseña el paso, lo que se esperaba y lo que había.
        if (!c.bien && !c.pasos.isEmpty()) {
            const PasoHecho& ultimo = c.pasos.last();
            out << "<div class=\"porque\"><b>" << escapar(ultimo.paso.verbo) << ": "
                << escapar(ultimo.paso.valor) << "</b><br>"
                << escapar(ultimo.porque) << "<br>"
                << "<span style=\"color:var(--tenue);font-size:12px\">"
                << escapar(QFileInfo(c.archivo).fileName()) << ":"
                << ultimo.paso.linea << "</span></div>\n";
        }

        // Y las dos capturas juntas: el antes y el después es lo que dice qué
        // pasó.
        QStringList fotos;
        for (const PasoHecho& p : c.pasos)
            if (!p.captura.isEmpty()) fotos.append(p.captura);
        if (!fotos.isEmpty()) {
            const QStringList dos = fotos.mid(qMax(0, fotos.size() - 2));
            out << "<div class=\"antesydespues\">\n";
            for (int i = 0; i < dos.size(); ++i) {
                const bool esLaUltima = i == dos.size() - 1;
                out << "<div class=\"foto\"><span>"
                    << (dos.size() > 1 && !esLaUltima ? "antes"
                                                      : (c.bien ? "captura" : "al fallar"))
                    << "</span><img src=\"" << escapar(relativa(carpeta, dos.at(i)))
                    << "\" alt=\"\"></div>\n";
            }
            out << "</div>\n";
        }
        out << "</details>\n";
    }

    out << "<p class=\"pie\">Esta página no pide nada a internet: se abre igual "
           "sin conexión.<br>Lo que estas pruebas <b>no</b> cubren —la animación de "
           "apertura, el atajo global, la densidad por monitor, el menú del clic "
           "derecho y el instalador— se comprueba a mano: está en "
           "<code>VERIFY-WINDOWS.md</code>.</p>\n";
    out << "</div>\n</body>\n</html>\n";
    return true;
}

// ── el histórico ────────────────────────────────────────────────────────────

bool ReporteDePruebas::escribirHistorico(const QString& raiz, int cuantasSeGuardan,
                                         QString* porque) {
    QDir d(raiz);
    if (!d.exists()) {
        if (porque) *porque = QStringLiteral("no existe %1").arg(raiz);
        return false;
    }

    // Las carpetas de cada ejecución se llaman por su fecha, así que ordenarlas
    // por nombre es ordenarlas por cuándo fueron.
    QStringList ejecuciones =
        d.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    std::reverse(ejecuciones.begin(), ejecuciones.end());

    // El tope. Una carpeta que crece sin límite acaba llena de capturas de hace
    // ocho meses, y las capturas son lo que pesa.
    if (cuantasSeGuardan > 0 && ejecuciones.size() > cuantasSeGuardan) {
        for (const QString& vieja : ejecuciones.mid(cuantasSeGuardan))
            QDir(d.filePath(vieja)).removeRecursively();
        ejecuciones = ejecuciones.mid(0, cuantasSeGuardan);
    }

    QFile f(d.filePath(QStringLiteral("index.html")));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (porque) *porque = QStringLiteral("no se pudo escribir en %1").arg(raiz);
        return false;
    }

    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out << "<!doctype html>\n<html lang=\"es\">\n<head>\n<meta charset=\"utf-8\">\n"
        << "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
        << "<title>Lemon · las últimas pruebas</title>\n<style>" << kEstilo
        << "</style>\n</head>\n<body>\n<div class=\"hoja\">\n"
        << "<div class=\"cabecera\"><h1>Lemon <span class=\"gota\">·</span> "
        << "las últimas pruebas</h1></div>\n";

    if (ejecuciones.isEmpty())
        out << "<p class=\"nada\">Todavía no se ha corrido ninguna.</p>\n";

    for (const QString& cual : ejecuciones)
        out << "<details class=\"caso\"><summary><span class=\"marca\">·</span>"
            << "<a href=\"" << escapar(cual) << "/index.html\">" << escapar(cual)
            << "</a></summary></details>\n";

    out << "</div>\n</body>\n</html>\n";
    return true;
}

}  // namespace lemon
