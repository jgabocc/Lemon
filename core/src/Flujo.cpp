#include "lemon/Flujo.h"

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

}  // namespace lemon
