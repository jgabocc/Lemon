#include "GuionDePruebas.h"
#include <QApplication>

#include <QTimer>

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QRegularExpression>
#include <QTextStream>

#include "Escenario.h"

namespace lemon {

namespace {

// Cuánto se espera como mucho cuando el caso no dice otra cosa.
//
// Cinco segundos: lo bastante para que una búsqueda o una animación lleguen en
// una máquina lenta, y lo bastante poco para que una suite entera con algo roto
// no se quede colgada media hora.
constexpr int kTopeMs = 5000;

QString canonico(const QString& verbo) {
    static const QHash<QString, QString> kAlias = {
        {QStringLiteral("nombre"), QStringLiteral("name")},
        {QStringLiteral("pasos"), QStringLiteral("steps")},
        {QStringLiteral("tecla"), QStringLiteral("key")},
        {QStringLiteral("escribir"), QStringLiteral("type")},
        {QStringLiteral("clic"), QStringLiteral("click")},
        {QStringLiteral("rodar"), QStringLiteral("scroll")},
        {QStringLiteral("esperar"), QStringLiteral("wait")},
        {QStringLiteral("leer"), QStringLiteral("read")},
        {QStringLiteral("captura"), QStringLiteral("screenshot")},
        {QStringLiteral("estado"), QStringLiteral("state")},
        {QStringLiteral("comprobar"), QStringLiteral("assert")},
    };
    return kAlias.value(verbo.toLower(), verbo.toLower());
}

// Quita las comillas de fuera, si las lleva.
QString sinComillas(const QString& texto) {
    QString t = texto.trimmed();
    if (t.size() >= 2 && t.startsWith(QLatin1Char('"')) && t.endsWith(QLatin1Char('"')))
        return t.mid(1, t.size() - 2);
    return t;
}

bool esQueSi(const QString& v) {
    const QString t = v.trimmed().toLower();
    return t == QLatin1String("yes") || t == QLatin1String("si")
           || t == QLatin1String("sí") || t == QLatin1String("true")
           || t == QLatin1String("1");
}

}  // namespace

QJsonObject PasoHecho::aJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("verb"), paso.verbo);
    o.insert(QStringLiteral("value"), paso.valor);
    o.insert(QStringLiteral("line"), paso.linea);
    o.insert(QStringLiteral("ok"), bien);
    o.insert(QStringLiteral("ms"), ms);
    if (!porque.isEmpty()) o.insert(QStringLiteral("why"), porque);
    if (!leido.isEmpty()) o.insert(QStringLiteral("read"), leido);
    if (!captura.isEmpty()) o.insert(QStringLiteral("screenshot"), captura);
    if (!estado.isEmpty()) o.insert(QStringLiteral("state"), estado);
    return o;
}

QJsonObject CasoHecho::aJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("name"), nombre);
    o.insert(QStringLiteral("file"), archivo);
    o.insert(QStringLiteral("ok"), bien);
    o.insert(QStringLiteral("ms"), ms);

    QJsonArray lista;
    for (const PasoHecho& p : pasos) lista.append(p.aJson());
    o.insert(QStringLiteral("steps"), lista);
    return o;
}

// ── leer ────────────────────────────────────────────────────────────────────

Caso GuionDePruebas::leerTexto(const QString& texto, const QString& archivo,
                               QString* porque) {
    Caso caso;
    caso.archivo = archivo;

    const auto fallar = [&](int linea, const QString& que) {
        if (porque)
            *porque = QStringLiteral("%1:%2: %3").arg(archivo).arg(linea).arg(que);
        return Caso{};
    };

    // «- key: Alt+Space» o «- click: list/row[name="x"] --double».
    //
    // Un verbo puede llevar guion en medio —«open-with»— y puede no llevar
    // valor: «- state» es un paso entero.
    static const QRegularExpression dePaso(
        QStringLiteral("^-\\s*([A-Za-z][A-Za-z-]*)\\s*(?::\\s*(.*))?$"));
    static const QRegularExpression deClave(
        QStringLiteral("^([A-Za-z][A-Za-z-]*)\\s*:\\s*(.*)$"));

    const QStringList lineas = texto.split(QLatin1Char('\n'));
    bool dentroDePasos = false;

    for (int n = 0; n < lineas.size(); ++n) {
        QString l = lineas.at(n).trimmed();
        if (l.isEmpty() || l.startsWith(QLatin1Char('#'))) continue;

        // Un paso.
        const QRegularExpressionMatch mp = dePaso.match(l);
        if (mp.hasMatch()) {
            if (!dentroDePasos)
                return fallar(n + 1, QStringLiteral("un paso fuera de «steps:»"));

            Paso p;
            p.linea = n + 1;
            p.verbo = canonico(mp.captured(1));
            QString resto = mp.captured(2).trimmed();

            // Las banderas van al final y no forman parte del valor.
            for (const auto& par :
                 {QPair<QString, bool*>{QStringLiteral("--double"), &p.doble},
                  QPair<QString, bool*>{QStringLiteral("--doble"), &p.doble},
                  QPair<QString, bool*>{QStringLiteral("--ctrl"), &p.conControl},
                  QPair<QString, bool*>{QStringLiteral("--shift"), &p.conMayusculas},
                  QPair<QString, bool*>{QStringLiteral("--mayus"), &p.conMayusculas}}) {
                if (!resto.contains(par.first)) continue;
                *par.second = true;
                resto.remove(par.first);
            }

            static const QRegularExpression deLuego(
                QStringLiteral("--later\\s+(\\d+)"));
            const QRegularExpressionMatch ml = deLuego.match(resto);
            if (ml.hasMatch()) {
                p.masTardeMs = ml.captured(1).toInt();
                resto.remove(ml.capturedStart(), ml.capturedLength());
            }

            static const QRegularExpression deTope(
                QStringLiteral("--timeout\\s+(\\d+)"));
            const QRegularExpressionMatch mt = deTope.match(resto);
            if (mt.hasMatch()) {
                p.topeMs = mt.captured(1).toInt();
                resto.remove(mt.capturedStart(), mt.capturedLength());
            }

            // Un `\n` escrito a mano es un salto de linea de verdad.
            //
            // Un paso ocupa una linea del archivo, y hay valores que necesitan
            // varias: una macro declara sus permisos en la primera y el codigo
            // va debajo. Sin esto, un caso no puede probar una macro con
            // permisos, que es justo lo que hay que probar.
            p.valor = sinComillas(resto).replace(QStringLiteral("\\n"),
                                                 QStringLiteral("\n"));
            caso.pasos.append(p);

            // `screenshot: yes` colgando del paso anterior no existe: la captura
            // a mano es su propio paso, que es más fácil de leer.
            continue;
        }

        // Una clave suelta: name, steps.
        const QRegularExpressionMatch mc = deClave.match(l);
        if (!mc.hasMatch())
            return fallar(n + 1, QStringLiteral("no se entiende «%1»").arg(l));

        const QString clave = canonico(mc.captured(1));
        const QString valor = mc.captured(2).trimmed();

        if (clave == QLatin1String("name")) {
            caso.nombre = sinComillas(valor);
        } else if (clave == QLatin1String("steps")) {
            dentroDePasos = true;
        } else if (clave == QLatin1String("screenshot")) {
            // Marca el paso anterior.
            if (caso.pasos.isEmpty())
                return fallar(n + 1,
                              QStringLiteral("«screenshot» sin ningún paso delante"));
            caso.pasos.last().captura = esQueSi(valor);
        } else {
            return fallar(n + 1, QStringLiteral("«%1» no se sabe qué es").arg(clave));
        }
    }

    if (caso.nombre.isEmpty()) caso.nombre = QFileInfo(archivo).completeBaseName();
    if (caso.pasos.isEmpty()) {
        if (porque)
            *porque = QStringLiteral("%1: no hay ningún paso").arg(archivo);
        return {};
    }
    return caso;
}

Caso GuionDePruebas::leerArchivo(const QString& ruta, QString* porque) {
    QFile f(ruta);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (porque) *porque = QStringLiteral("no se pudo abrir %1").arg(ruta);
        return {};
    }
    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);
    return leerTexto(in.readAll(), ruta, porque);
}

QStringList GuionDePruebas::casosEn(const QString& ruta) {
    const QFileInfo info(ruta);
    if (info.isFile()) return {info.absoluteFilePath()};
    if (!info.isDir()) return {};

    QStringList todos;
    QDir d(ruta);
    for (const QFileInfo& f :
         d.entryInfoList({QStringLiteral("*.lemontest"), QStringLiteral("*.txt")},
                         QDir::Files, QDir::Name))
        todos.append(f.absoluteFilePath());
    return todos;
}

// ── correr ──────────────────────────────────────────────────────────────────

CasoHecho GuionDePruebas::correr(Escenario& escenario, const Caso& caso,
                                 const QString& carpetaCapturas,
                                 const VerboDeFuera& m_extra) {
    CasoHecho hecho;
    hecho.nombre = caso.nombre;
    hecho.archivo = caso.archivo;
    hecho.bien = true;

    QElapsedTimer total;
    total.start();

    // Las capturas se guardan con cuidado: una por paso hace reportes de
    // cientos de megas que nadie abre. Solo en el paso que falla, en el
    // anterior —el antes y el después es lo que dice qué pasó— y en los que el
    // caso marca a mano.
    const auto dondeGuardar = [&](int cual) -> QString {
        QDir().mkpath(carpetaCapturas);
        const QString nombre =
            QStringLiteral("%1-%2.png")
                .arg(QString(caso.nombre).replace(QRegularExpression(
                         QStringLiteral("[^A-Za-z0-9]+")), QStringLiteral("-")))
                .arg(cual, 3, 10, QLatin1Char('0'));
        return QDir(carpetaCapturas).filePath(nombre);
    };

    const auto sacarCaptura = [&](int cual) -> QString {
        if (carpetaCapturas.isEmpty()) return {};
        const QString ruta = dondeGuardar(cual);
        QString noSePudo;
        if (!escenario.captura(ruta, &noSePudo)) return {};
        return ruta;
    };

    // El retrato de antes de cada paso, en memoria.
    //
    // Cuando se sabe que un paso ha fallado, el estado de antes ya no existe:
    // hay que haberlo retratado ya. Se guarda uno solo y solo se escribe en
    // disco si el paso siguiente falla, que es cuando sirve de algo.
    QPixmap antesDelPaso;

    // ── las rutas, **en un solo sitio y para todos los verbos** ──────────
    //
    // `%TEMP%` y `%CASOS%` se resolvian solo en los verbos que necesitan el
    // resto de Lemon, y `type` no es uno de ellos: un caso que escribia una ruta
    // en la barra escribia el `%CASOS%` tal cual y no encontraba nada. Aqui vale
    // para todos, que es donde tenia que estar desde el principio.
    const QString juntoAlCaso = QFileInfo(caso.archivo).absolutePath();
    const auto conLasRutas = [&juntoAlCaso](QString valor) {
        static const QRegularExpression deVariable(
            QStringLiteral("%([A-Za-z_][A-Za-z0-9_]*)%"));
        QRegularExpressionMatch m;
        while ((m = deVariable.match(valor)).hasMatch()) {
            const QString cual = m.captured(1);
            const QString con =
                cual.compare(QStringLiteral("CASOS"), Qt::CaseInsensitive) == 0
                    ? QDir::toNativeSeparators(juntoAlCaso)
                    : qEnvironmentVariable(cual.toLocal8Bit().constData());
            valor.replace(m.capturedStart(), m.capturedLength(), con);
        }
        return valor;
    };

    for (int n = 0; n < caso.pasos.size(); ++n) {
        Paso p = caso.pasos.at(n);
        p.valor = conLasRutas(p.valor);
        PasoHecho ph;
        ph.paso = p;

        if (!carpetaCapturas.isEmpty()) antesDelPaso = escenario.retrato();

        QElapsedTimer reloj;
        reloj.start();

        QString porque;
        if (p.verbo == QLatin1String("key")) {
            ph.bien = p.masTardeMs > 0
                          ? escenario.teclaMasTarde(p.valor, p.masTardeMs, &porque)
                          : escenario.tecla(p.valor, &porque);
        } else if (p.verbo == QLatin1String("type")) {
            ph.bien = p.masTardeMs > 0
                          ? escenario.escribirMasTarde(p.valor, p.masTardeMs, &porque)
                          : escenario.escribir(p.valor, &porque);
        } else if (p.verbo == QLatin1String("type-in")
                   || p.verbo == QLatin1String("escribir-en")) {
            // `type-in: <pieza>|<texto>` —escribir dentro de una casilla con
            // nombre—. Sin esto un caso solo puede escribir en la barra, y toda
            // la configuracion se queda sin poder rellenarse.
            const int corte = p.valor.indexOf(QLatin1Char('|'));
            if (corte <= 0) {
                ph.bien = false;
                porque = QStringLiteral("type-in pide «pieza|texto»");
            } else {
                ph.bien = escenario.escribirEn(p.valor.left(corte),
                                               p.valor.mid(corte + 1), &porque);
            }
        } else if (p.verbo == QLatin1String("click")) {
            ph.bien = escenario.clic(p.valor, p.doble, p.conControl,
                                     p.conMayusculas, &porque);
        } else if (p.verbo == QLatin1String("scroll")) {
            const QStringList trozos = p.valor.split(QLatin1Char(' '),
                                                     Qt::SkipEmptyParts);
            ph.bien = trozos.size() >= 2
                      && escenario.rodar(trozos.first(), trozos.at(1).toInt(),
                                         &porque);
            if (trozos.size() < 2)
                porque = QStringLiteral("se escribe «scroll: <selector> <cuánto>»");
        } else if (p.verbo == QLatin1String("wait")) {
            ph.bien = escenario.esperar(p.valor, p.topeMs > 0 ? p.topeMs : kTopeMs,
                                        &porque);
        } else if (p.verbo == QLatin1String("read")) {
            ph.bien = escenario.leer(p.valor, &ph.leido, &porque);
        } else if (p.verbo == QLatin1String("assert")) {
            ph.bien = escenario.comprobar(p.valor, &porque);
        } else if (p.verbo == QLatin1String("seed")
                   || p.verbo == QLatin1String("open-with")
                   || p.verbo == QLatin1String("clipboard")
                   || p.verbo == QLatin1String("macro")
                   || p.verbo == QLatin1String("macro-start")
                   || p.verbo == QLatin1String("fake-downloads")
                   || p.verbo == QLatin1String("permissions")
                   || p.verbo == QLatin1String("macro-fails")
                   || p.verbo == QLatin1String("macro-save")
                   || p.verbo == QLatin1String("macro-star")
                   || p.verbo == QLatin1String("tab")
                   || p.verbo == QLatin1String("config")
                   || p.verbo == QLatin1String("fake-share")
                   || p.verbo == QLatin1String("fake-api")
                   || p.verbo == QLatin1String("policy")
                   || p.verbo == QLatin1String("search-under")
                   || p.verbo == QLatin1String("hotkey")
                   || p.verbo == QLatin1String("menu")
                   || p.verbo == QLatin1String("write-file")
                   || p.verbo == QLatin1String("capture")
                   || p.verbo == QLatin1String("file")
                   || p.verbo == QLatin1String("no-file")
                   || p.verbo == QLatin1String("order")
                   || p.verbo == QLatin1String("order-fails")
                   || p.verbo == QLatin1String("order-says")
                   || p.verbo == QLatin1String("deny-read")
                   || p.verbo == QLatin1String("allow-read")
                   || p.verbo == QLatin1String("lang")) {
            // Los que necesitan el resto de Lemon, no solo la ventana. El
            // guion no los sabe hacer: los hace quien lo llama.
            //
            // Con reloj, la foto se pide **mas tarde**: para retratar lo que hay
            // mientras algo espera dentro de un bucle anidado, que es justo
            // cuando el guion no puede dar un paso mas.
            if (p.verbo == QLatin1String("capture") && p.masTardeMs > 0 && m_extra) {
                const auto suyo = m_extra;
                const QString donde = p.valor;
                QTimer::singleShot(p.masTardeMs, [suyo, donde] {
                    QString leido;
                    QString daIgual;
                    suyo(QStringLiteral("capture"), donde, &leido, &daIgual);
                });
                ph.bien = true;
            } else if (m_extra) {
                ph.bien = m_extra(p.verbo, p.valor, &ph.leido, &porque);
            } else {
                porque = QStringLiteral("«%1» no se puede desde aquí").arg(p.verbo);
                ph.bien = false;
            }
        } else if (p.verbo == QLatin1String("pause")
                   || p.verbo == QLatin1String("pausa")) {
            // ── esperar y ya ─────────────────────────────────
            //
            // `wait` espera **a algo**, que es lo que hay que hacer casi
            // siempre: esperar por un reloj es esperar a que se cumpla el reloj,
            // no a que pase lo que hacia falta.
            //
            // Pero para una captura hace falta lo otro: que la ventana este no
            // solo puesta sino **acabada de pintar**, con sus iconos traidos y
            // sus filas medidas. Eso no tiene una senal a la que engancharse, y
            // un segundo de sobra en una captura no le hace dano a nadie.
            const int cuanto = qBound(0, p.valor.trimmed().toInt(), 10000);
            QElapsedTimer reloj;
            reloj.start();
            while (reloj.elapsed() < cuanto)
                QApplication::processEvents(QEventLoop::AllEvents, 20);
            ph.bien = true;
        } else if (p.verbo == QLatin1String("state")) {
            ph.estado = escenario.estado();
            ph.bien = true;
        } else if (p.verbo == QLatin1String("screenshot")) {
            const QString donde = p.valor.isEmpty() ? sacarCaptura(n + 1) : p.valor;
            if (!p.valor.isEmpty()) {
                ph.bien = escenario.captura(p.valor, &porque);
                ph.captura = ph.bien ? p.valor : QString();
            } else {
                ph.captura = donde;
                ph.bien = !donde.isEmpty() || carpetaCapturas.isEmpty();
            }
        } else {
            porque = QStringLiteral("«%1» no es un verbo").arg(p.verbo);
            ph.bien = false;
        }

        ph.ms = reloj.elapsed();
        ph.porque = porque;
        // El estado después de cada paso: ya lo devuelve `state` y no cuesta
        // nada, y es lo que hace legible un reporte.
        if (ph.estado.isEmpty()) ph.estado = escenario.estado();

        if (p.captura && ph.captura.isEmpty()) ph.captura = sacarCaptura(n + 1);

        if (!ph.bien) {
            // El que falla y el de antes. Sin el de antes no se ve qué pasó.
            if (ph.captura.isEmpty()) ph.captura = sacarCaptura(n + 1);
            if (!hecho.pasos.isEmpty() && hecho.pasos.last().captura.isEmpty()
                && !antesDelPaso.isNull() && !carpetaCapturas.isEmpty()) {
                const QString antes = dondeGuardar(n);
                if (antesDelPaso.save(antes, "PNG"))
                    hecho.pasos.last().captura = antes;
            }
            hecho.bien = false;
            hecho.pasos.append(ph);
            break;  // no se sigue: los pasos de después ya no significan nada
        }

        hecho.pasos.append(ph);
    }

    hecho.ms = total.elapsed();
    return hecho;
}

}  // namespace lemon
