#include "lemon/Flujo.h"

#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

namespace lemon {
namespace {

// `{{ paso.pieza }}` — con o sin espacios, y la pieza puede faltar o llevar
// puntos. Lo que no se admite es una llave dentro de otra: anidar referencias
// haría que el orden dependiera de resolverlas, y el orden se decide antes.
const QRegularExpression& elPatron() {
    static const QRegularExpression suyo(
        QStringLiteral(R"(\{\{\s*([A-Za-z0-9_-]+)\s*(?:\.\s*([A-Za-z0-9_.\[\]-]+?)\s*)?\}\})"));
    return suyo;
}

}  // namespace

QList<QPair<QString, QString>> Flujo::referenciasDe(const QString& texto) {
    QList<QPair<QString, QString>> fuera;
    auto it = elPatron().globalMatch(texto);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        fuera.append({m.captured(1), m.captured(2)});
    }
    return fuera;
}

QHash<QString, QStringList> Flujo::dependencias() const {
    QHash<QString, QStringList> fuera;
    for (const PasoDelFlujo& p : pasos) {
        QStringList suyas;
        // Lo que mete en sus partes, y tambien lo que hay en la propia
        // sentencia: `select id from clientes where nombre = {{quien.nombre}}`
        // es una dependencia igual que si estuviera en un `body`.
        QStringList textos{p.cual};
        for (auto it = p.valores.constBegin(); it != p.valores.constEnd(); ++it)
            textos.append(it.value());

        for (const QString& t : textos)
            for (const auto& ref : referenciasDe(t))
                if (!suyas.contains(ref.first)) suyas.append(ref.first);

        fuera.insert(p.nombre, suyas);
    }
    return fuera;
}

QList<QuejaDelFlujo> Flujo::revisar() const {
    QList<QuejaDelFlujo> quejas;

    // ── nombres ─────────────────────────────────────────────────────────
    QSet<QString> vistos;
    for (const PasoDelFlujo& p : pasos) {
        if (p.nombre.trimmed().isEmpty()) {
            QuejaDelFlujo q;
            q.que = QuejaDelFlujo::Que::NombreVacio;
            q.paso = p.cual;
            quejas.append(q);
            continue;
        }
        if (vistos.contains(p.nombre)) {
            // **Dos pasos que se llaman igual no son un detalle de estilo.**
            // `{{auth.token}}` tendria dos respuestas, y elegir una seria
            // adivinar cual queria quien lo escribio.
            QuejaDelFlujo q;
            q.que = QuejaDelFlujo::Que::NombreRepetido;
            q.paso = p.nombre;
            quejas.append(q);
            continue;
        }
        vistos.insert(p.nombre);
    }

    const QHash<QString, QStringList> deQuien = dependencias();

    // ── referencias que no van a ningun sitio ───────────────────────────
    for (const PasoDelFlujo& p : pasos) {
        for (const QString& deQue : deQuien.value(p.nombre)) {
            if (deQue == p.nombre) {
                QuejaDelFlujo q;
                q.que = QuejaDelFlujo::Que::SeLlamaASiMismo;
                q.paso = p.nombre;
                quejas.append(q);
                continue;
            }
            if (!vistos.contains(deQue)) {
                QuejaDelFlujo q;
                q.que = QuejaDelFlujo::Que::NoExisteEsePaso;
                q.paso = p.nombre;
                q.otro = deQue;
                quejas.append(q);
            }
        }
    }

    // ── ciclos ──────────────────────────────────────────────────────────
    //
    // Se ordena de mentira: lo que quede sin poder colocarse es lo que se
    // espera a si mismo, en corro. No hace falta encontrar el corro entero para
    // decir que lo hay, pero si decir **quienes estan dentro**, que es lo que
    // permite ir a arreglarlo.
    QHash<QString, int> cuantasEspera;
    for (const PasoDelFlujo& p : pasos) {
        int cuantas = 0;
        for (const QString& deQue : deQuien.value(p.nombre))
            if (vistos.contains(deQue) && deQue != p.nombre) ++cuantas;
        cuantasEspera.insert(p.nombre, cuantas);
    }

    QStringList colocados;
    bool seMovioAlgo = true;
    while (seMovioAlgo) {
        seMovioAlgo = false;
        for (const PasoDelFlujo& p : pasos) {
            if (colocados.contains(p.nombre)) continue;
            if (cuantasEspera.value(p.nombre) != 0) continue;

            colocados.append(p.nombre);
            seMovioAlgo = true;
            for (const PasoDelFlujo& otro : pasos) {
                if (colocados.contains(otro.nombre)) continue;
                if (deQuien.value(otro.nombre).contains(p.nombre))
                    cuantasEspera[otro.nombre] -= 1;
            }
        }
    }

    for (const PasoDelFlujo& p : pasos) {
        if (colocados.contains(p.nombre)) continue;
        if (p.nombre.trimmed().isEmpty()) continue;
        QuejaDelFlujo q;
        q.que = QuejaDelFlujo::Que::Ciclo;
        q.paso = p.nombre;
        quejas.append(q);
    }

    return quejas;
}

QStringList Flujo::orden() const {
    // Quien pregunta el orden de algo roto se merece un «no hay orden», no la
    // mitad de uno: media vuelta hecha es peor que ninguna.
    if (!revisar().isEmpty()) return {};

    const QHash<QString, QStringList> deQuien = dependencias();
    QStringList fuera;

    bool seMovioAlgo = true;
    while (seMovioAlgo && fuera.size() < pasos.size()) {
        seMovioAlgo = false;
        // **En el orden en que estan escritos.** Entre dos que no se necesitan
        // manda el que va antes en la lista: un orden que cambia entre dos
        // vueltas iguales no se puede leer, y el plan que se ensena antes de
        // correr tiene que ser el que se va a hacer.
        for (const PasoDelFlujo& p : pasos) {
            if (fuera.contains(p.nombre)) continue;

            bool listo = true;
            for (const QString& deQue : deQuien.value(p.nombre))
                if (!fuera.contains(deQue)) {
                    listo = false;
                    break;
                }
            if (!listo) continue;

            fuera.append(p.nombre);
            seMovioAlgo = true;
        }
    }
    return fuera;
}

// ── sacar un valor ─────────────────────────────────────────

namespace {

// Un valor de JSON como texto, si es **una sola cosa**. Un objeto o una lista no
// lo son: meterlos en una cabecera dejaria un `[object Object]` de los de toda la
// vida, que es un fallo que se ve en produccion y no antes.
bool comoTexto(const QJsonValue& v, QString* fuera) {
    if (v.isString()) {
        *fuera = v.toString();
        return true;
    }
    if (v.isDouble()) {
        const double d = v.toDouble();
        // Sin `.0` detras cuando es entero: un `id` de 7 no se manda como «7.0».
        if (d == qint64(d)) {
            *fuera = QString::number(qint64(d));
            return true;
        }

        // ── y con decimales, **entero, no redondeado** ───────────────────
        //
        // `QString::number(d)` usa seis cifras significativas. Una tasa de
        // 787.5196 salia «787.52» **sin decir nada**, el flujo seguia tan
        // tranquilo y mandaba el numero equivocado. Es exactamente el fallo que
        // estas reglas existen para evitar: el flujo funciona, y lo que va
        // dentro no es lo que era.
        //
        // Se busca la escritura mas corta que **vuelve a dar el mismo numero**:
        // quince cifras, luego dieciseis, luego diecisiete. Diecisiete siempre
        // vale para un `double`, pero empezar por ahi daria
        // «787.51959999999997», que es el mismo numero escrito de una forma que
        // nadie quiere pegar en ningun sitio.
        for (int cifras = 15; cifras <= 17; ++cifras) {
            const QString texto = QString::number(d, 'g', cifras);
            if (texto.toDouble() == d) {
                *fuera = texto;
                return true;
            }
        }
        *fuera = QString::number(d, 'g', 17);
        return true;
    }
    if (v.isBool()) {
        *fuera = v.toBool() ? QStringLiteral("true") : QStringLiteral("false");
        return true;
    }
    return false;
}

// Bajar por el camino `data.token` dentro de un objeto.
bool porElCamino(const QJsonValue& de, const QString& camino, QJsonValue* fuera) {
    QJsonValue donde = de;
    for (const QString& tramo : camino.split(QLatin1Char('.'), Qt::SkipEmptyParts)) {
        if (!donde.isObject()) return false;
        const QJsonObject o = donde.toObject();
        if (!o.contains(tramo)) return false;
        donde = o.value(tramo);
    }
    *fuera = donde;
    return true;
}

ValorSacado noSePudo(const QString& porque) {
    ValorSacado v;
    v.vale = false;
    v.porque = porque;
    return v;
}

ValorSacado siSePudo(const QString& texto) {
    ValorSacado v;
    v.vale = true;
    v.texto = texto;
    return v;
}

}  // namespace

ValorSacado Flujo::sacarDe(const LoQueDioUnPaso& lo, const QString& pieza) {
    if (lo.clase == ClaseDePaso::Consulta) {
        // **La fila no se adivina.**
        if (lo.filas.isEmpty())
            return noSePudo(QStringLiteral(
                "la consulta no trajo ninguna fila, y hace falta un valor"));
        if (lo.filas.size() > 1)
            return noSePudo(
                QStringLiteral("la consulta trajo %1 filas y hace falta una: "
                               "acotala, o pidele una con LIMIT 1")
                    .arg(lo.filas.size()));

        const QStringList fila = lo.filas.first();

        // Sin columna: vale si solo hay una. Si hay varias, se dice cuales para
        // poder elegir, que es mas util que decir que faltaba elegir.
        if (pieza.trimmed().isEmpty()) {
            if (lo.columnas.size() == 1 && !fila.isEmpty()) return siSePudo(fila.first());
            return noSePudo(
                QStringLiteral("la consulta trae %1 columnas y hay que decir "
                               "cual: %2")
                    .arg(lo.columnas.size())
                    .arg(lo.columnas.join(QStringLiteral(", "))));
        }

        const int donde = lo.columnas.indexOf(pieza);
        if (donde < 0 || donde >= fila.size())
            return noSePudo(QStringLiteral("la consulta no trae ninguna columna "
                                           "«%1». Trae: %2")
                                .arg(pieza, lo.columnas.join(QStringLiteral(", "))));
        return siSePudo(fila.at(donde));
    }

    // ── peticiones y macros ───────────────────────────────
    //
    // Una macro que no devuelve nada no sirve de paso: no hay valor que meter en
    // ningun sitio, y seguir con vacio manda una llamada a medias.
    if (lo.json.isNull() || lo.json.isUndefined())
        return noSePudo(lo.clase == ClaseDePaso::Macro
                            ? QStringLiteral("la macro no devolvio nada")
                            : QStringLiteral("la peticion no contesto nada"));

    QJsonValue donde = lo.json;
    if (!pieza.trimmed().isEmpty()) {
        if (!porElCamino(lo.json, pieza, &donde))
            return noSePudo(
                QStringLiteral("lo que contesto no trae «%1»").arg(pieza));
    }

    QString texto;
    if (!comoTexto(donde, &texto))
        return noSePudo(
            pieza.trimmed().isEmpty()
                ? QStringLiteral("lo que contesto no es un solo valor: di que "
                                 "pieza hace falta")
                : QStringLiteral("«%1» no es un solo valor").arg(pieza));
    return siSePudo(texto);
}

bool Flujo::sustituir(const QString& texto,
                      const QHash<QString, LoQueDioUnPaso>& hechos, QString* fuera,
                      QString* porque) {
    QString suyo = texto;

    // De atras adelante, para que cambiar uno no mueva el sitio de los demas.
    QList<QRegularExpressionMatch> cuales;
    auto it = elPatron().globalMatch(texto);
    while (it.hasNext()) cuales.append(it.next());

    for (int n = cuales.size() - 1; n >= 0; --n) {
        const QRegularExpressionMatch& m = cuales.at(n);
        const QString deQuien = m.captured(1);
        const QString pieza = m.captured(2);

        if (!hechos.contains(deQuien)) {
            if (porque)
                *porque = QStringLiteral("todavia no se ha hecho «%1»").arg(deQuien);
            return false;
        }

        const ValorSacado v = sacarDe(hechos.value(deQuien), pieza);
        if (!v.vale) {
            // **A medias no se manda nada.** Con el nombre del paso delante: sin
            // el, quien lo lee tiene que adivinar cual de siete fue.
            if (porque)
                *porque = QStringLiteral("«%1»: %2").arg(deQuien, v.porque);
            return false;
        }
        suyo.replace(m.capturedStart(), m.capturedLength(), v.texto);
    }

    if (fuera) *fuera = suyo;
    return true;
}

}  // namespace lemon
