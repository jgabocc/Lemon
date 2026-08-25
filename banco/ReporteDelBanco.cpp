#include "ReporteDelBanco.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QTextStream>

#include "lemon/Ajustes.h"

namespace lemon {
namespace {

QString escapar(const QString& que) {
    QString fuera = que;
    fuera.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    fuera.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    fuera.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    fuera.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
    return fuera;
}

QString conDosDecimales(double x) { return QString::number(x, 'f', 2); }

// La medición que se llama igual en la otra vuelta. Se busca por módulo y
// nombre: comparar por posición se rompe en cuanto alguien añade una medición
// en medio, y entonces el informe dice que todo cambió.
const Medicion* laMisma(const Vuelta& donde, const Medicion& cual) {
    for (const Medicion& otra : donde.mediciones)
        if (otra.modulo == cual.modulo && otra.que == cual.que) return &otra;
    return nullptr;
}

// Cuánto cambió, en tanto por ciento. Positivo es **peor**: aquí todo lo que se
// mide es coste, y menos es mejor.
double cuantoCambio(double ahora, double antes) {
    if (antes <= 0) return 0;
    return (ahora - antes) / antes * 100.0;
}

const char* kEstilo = R"(
:root { color-scheme: dark; }
body { margin:0; padding:32px; background:#0d1410; color:#dfe7e0;
       font-family:"Segoe UI",system-ui,sans-serif; font-size:14px; }
h1 { font-size:20px; margin:0 0 4px; color:#f2f7f2; }
.cuando { color:#8fa093; margin-bottom:20px; }
.aviso { background:#3a2a10; border:1px solid #7a5a20; border-radius:8px;
         padding:12px 16px; margin:0 0 20px; color:#f0d9a8; }
.filtros { margin:0 0 16px; }
.filtros button { background:#182018; color:#b9c7bc; border:1px solid #2a352c;
                  border-radius:999px; padding:6px 14px; margin:0 6px 6px 0;
                  cursor:pointer; font-size:13px; }
.filtros button.puesto { background:#26361f; color:#dff0d8; border-color:#4d7a3a; }
table { border-collapse:collapse; width:100%; }
th, td { text-align:left; padding:8px 12px; border-bottom:1px solid #1e2820; }
th { color:#8fa093; font-weight:600; font-size:12px; text-transform:uppercase;
     letter-spacing:.04em; }
td.n { text-align:right; font-variant-numeric:tabular-nums; }
tr.rozando td { background:#2a1f10; }
tr.pasado td { background:#33161a; }
.peor { color:#e88; } .mejor { color:#8d8; } .igual { color:#8fa093; }
.chapa { display:inline-block; font-size:11px; padding:2px 8px; border-radius:999px;
         background:#3a2a10; color:#f0d9a8; margin-left:8px; }
.modulo { color:#9fd39f; font-weight:600; }
h2 { font-size:15px; margin:28px 0 8px; color:#cfe0cf; }
a { color:#9fd39f; }
)";

const char* kGuion = R"(
const botones = document.querySelectorAll('.filtros button');
botones.forEach(b => b.addEventListener('click', () => {
  const cual = b.dataset.modulo;
  botones.forEach(o => o.classList.toggle('puesto', o === b));
  document.querySelectorAll('tr[data-modulo]').forEach(f => {
    f.style.display = (!cual || f.dataset.modulo === cual) ? '' : 'none';
  });
}));
)";

}  // namespace

QString ReporteDelBanco::carpeta() {
    return QDir(Ajustes::carpetaDatos()).filePath(QStringLiteral("banco"));
}

QStringList ReporteDelBanco::vueltas() {
    QDir d(carpeta());
    QStringList cuales = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    // De la más nueva a la más vieja: los nombres son fechas y ordenan solas.
    std::reverse(cuales.begin(), cuales.end());
    return cuales;
}

Vuelta ReporteDelBanco::leer(const QString& cual) {
    QFile f(QDir(carpeta()).filePath(cual + QStringLiteral("/datos.json")));
    if (!f.open(QIODevice::ReadOnly)) return {};
    return Vuelta::desdeJson(QJsonDocument::fromJson(f.readAll()).object());
}

QString ReporteDelBanco::guardar(const Vuelta& v, QString* porque) {
    const QString donde = QDir(carpeta()).filePath(v.cuando.isEmpty()
                                                       ? QStringLiteral("suelta")
                                                       : v.cuando);
    if (!QDir().mkpath(donde)) {
        if (porque) *porque = QStringLiteral("no se pudo crear %1").arg(donde);
        return {};
    }

    // Lo anterior **antes** de escribir lo nuevo: si no, la vuelta recién
    // guardada sería su propia anterior y la comparación saldría toda a cero.
    const QStringList habia = vueltas();
    Vuelta contra;
    QString nombreDeContra;
    for (const QString& una : habia) {
        if (una == v.cuando) continue;
        contra = leer(una);
        nombreDeContra = una;
        break;
    }

    QFile datos(QDir(donde).filePath(QStringLiteral("datos.json")));
    if (!datos.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (porque) *porque = QStringLiteral("no se pudo escribir en %1").arg(donde);
        return {};
    }
    datos.write(QJsonDocument(v.aJson()).toJson(QJsonDocument::Indented));
    datos.close();

    QFile pagina(QDir(donde).filePath(QStringLiteral("index.html")));
    if (!pagina.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (porque) *porque = QStringLiteral("no se pudo escribir en %1").arg(donde);
        return {};
    }
    QTextStream out(&pagina);
    out.setEncoding(QStringConverter::Utf8);
    out << comoHtml(v, contra, nombreDeContra);
    pagina.close();

    escribirElHistorico(porque);
    return donde;
}

QString ReporteDelBanco::comoHtml(const Vuelta& v, const Vuelta& contra,
                                  const QString& nombreDeContra) {
    QString fuera;
    QTextStream o(&fuera);

    o << "<!doctype html><html lang=\"es\"><head><meta charset=\"utf-8\">"
      << "<title>Banco de Lemon " << escapar(v.cuando) << "</title><style>"
      << kEstilo << "</style></head><body>";

    o << "<h1>Banco de Lemon</h1><div class=\"cuando\">" << escapar(v.cuando)
      << " · " << escapar(v.equipo) << " · " << escapar(v.version);
    if (!nombreDeContra.isEmpty())
        o << " · comparado con " << escapar(nombreDeContra);
    o << "</div>";

    // **El aviso de ruido, arriba del todo.** Tres de los cuatro fallos previos
    // eran esto y se perdieron horas decidiendo si eran reales.
    if (v.comoEstaba.cargado()) {
        o << "<div class=\"aviso\">El equipo estaba cargado mientras se medía: "
          << QString::number(v.comoEstaba.cpuDeFondo * 100.0, 'f', 0)
          << " % de CPU de fondo sobre " << v.comoEstaba.nucleos
          << " núcleos. Estas cifras no se pueden comparar con las de un equipo "
             "en reposo.</div>";
    }

    // ── lo que está rozando su límite ───────────────────────────────────
    QList<Medicion> apretadas;
    for (const Medicion& m : v.mediciones)
        if (m.rozando()) apretadas.append(m);

    if (!apretadas.isEmpty()) {
        o << "<h2>Rozando su límite</h2><table><tr><th>módulo</th><th>qué</th>"
             "<th>mediana</th><th>límite</th></tr>";
        for (const Medicion& m : apretadas) {
            o << "<tr class=\"" << (m.pasado() ? "pasado" : "rozando") << "\">"
              << "<td class=\"modulo\">" << escapar(m.modulo) << "</td><td>"
              << escapar(m.que) << "</td><td class=\"n\">" << conDosDecimales(m.mediana)
              << " " << escapar(m.unidad) << "</td><td class=\"n\">"
              << conDosDecimales(m.limite) << " " << escapar(m.unidad) << "</td></tr>";
        }
        o << "</table>";
    }

    // ── los filtros ─────────────────────────────────────────────────────
    QStringList cuales;
    for (const Medicion& m : v.mediciones)
        if (!cuales.contains(m.modulo)) cuales.append(m.modulo);

    o << "<h2>Todo</h2><div class=\"filtros\">"
      << "<button class=\"puesto\" data-modulo=\"\">todos</button>";
    for (const QString& c : cuales)
        o << "<button data-modulo=\"" << escapar(c) << "\">" << escapar(c)
          << "</button>";
    o << "</div>";

    o << "<table><tr><th>módulo</th><th>qué</th><th>mediana</th><th>peor</th>"
         "<th>muestras</th><th>CPU</th><th>pico</th><th>vs anterior</th></tr>";

    for (const Medicion& m : v.mediciones) {
        const Medicion* antes = laMisma(contra, m);
        const double cambio = antes ? cuantoCambio(m.mediana, antes->mediana) : 0;

        QString clase;
        if (m.pasado()) clase = QStringLiteral("pasado");
        else if (m.rozando()) clase = QStringLiteral("rozando");

        o << "<tr data-modulo=\"" << escapar(m.modulo) << "\" class=\"" << clase
          << "\"><td class=\"modulo\">" << escapar(m.modulo) << "</td><td>"
          << escapar(m.que);
        if (m.rozando())
            o << "<span class=\"chapa\">roza " << conDosDecimales(m.limite) << " "
              << escapar(m.unidad) << "</span>";
        o << "</td><td class=\"n\">" << conDosDecimales(m.mediana) << " "
          << escapar(m.unidad) << "</td><td class=\"n\">" << conDosDecimales(m.peor)
          << "</td><td class=\"n\">" << m.muestras << "</td><td class=\"n\">"
          << conDosDecimales(m.cpuMs) << " ms</td><td class=\"n\">"
          << conDosDecimales(m.picoMB) << " MB</td><td class=\"n ";

        if (!antes) {
            o << "igual\">nueva";
        } else if (qAbs(cambio) < 5.0) {
            o << "igual\">=";
        } else {
            o << (cambio > 0 ? "peor\">+" : "mejor\">")
              << QString::number(cambio, 'f', 0) << " %";
        }
        o << "</td></tr>";
    }
    o << "</table>";

    if (!v.loQueSeReinicia.isEmpty()) {
        o << "<h2>Qué se reinició entre módulos</h2><p class=\"cuando\">"
          << escapar(v.loQueSeReinicia.join(QStringLiteral(" · "))) << "</p>";
    }

    o << "<script>" << kGuion << "</script></body></html>";
    return fuera;
}

bool ReporteDelBanco::escribirElHistorico(QString* porque) {
    const QStringList todas = vueltas();

    // El tope: lo que sobra se borra, como en T2.
    for (int n = kCuantasSeGuardan; n < todas.size(); ++n)
        QDir(QDir(carpeta()).filePath(todas.at(n))).removeRecursively();

    QFile f(QDir(carpeta()).filePath(QStringLiteral("index.html")));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (porque) *porque = QStringLiteral("no se pudo escribir el historico");
        return false;
    }
    QTextStream o(&f);
    o.setEncoding(QStringConverter::Utf8);
    o << "<!doctype html><html lang=\"es\"><head><meta charset=\"utf-8\">"
      << "<title>Banco de Lemon</title><style>" << kEstilo
      << "</style></head><body><h1>Banco de Lemon</h1>"
      << "<div class=\"cuando\">Las últimas " << kCuantasSeGuardan
      << " vueltas.</div><table>";
    for (int n = 0; n < qMin(int(todas.size()), kCuantasSeGuardan); ++n) {
        const QString cual = todas.at(n);
        o << "<tr><td><a href=\"" << escapar(cual) << "/index.html\">"
          << escapar(cual) << "</a></td></tr>";
    }
    o << "</table></body></html>";
    return true;
}

QString ReporteDelBanco::comoTexto(const Vuelta& v, const Vuelta& contra) {
    QString fuera;
    QString moduloDeAntes;
    for (const Medicion& m : v.mediciones) {
        if (m.modulo != moduloDeAntes) {
            if (!moduloDeAntes.isEmpty()) fuera += QLatin1Char('\n');
            fuera += m.modulo + QLatin1Char('\n');
            moduloDeAntes = m.modulo;
        }

        QString cambio;
        if (const Medicion* antes = laMisma(contra, m)) {
            const double cuanto = cuantoCambio(m.mediana, antes->mediana);
            if (qAbs(cuanto) >= 5.0)
                cambio = QStringLiteral("  %1%2 %")
                             .arg(cuanto > 0 ? QStringLiteral("+") : QString())
                             .arg(cuanto, 0, 'f', 0);
        }

        fuera += QStringLiteral("  %1%2  %3 %4  (peor %5, n=%6)%7\n")
                     .arg(m.rozando() ? QStringLiteral("! ") : QStringLiteral("  "),
                          m.que.leftJustified(42, QLatin1Char(' ')),
                          QString::number(m.mediana, 'f', 2), m.unidad,
                          QString::number(m.peor, 'f', 2))
                     .arg(m.muestras)
                     .arg(cambio);
    }
    return fuera.trimmed();
}

}  // namespace lemon
