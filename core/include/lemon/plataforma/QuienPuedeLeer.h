// Quién puede leer qué, preguntado a Windows.
//
// Hoy el índice es de la máquina y la consulta no filtra. En un equipo con
// varios usuarios —RDP, VDI, un servidor compartido— alguien vería rutas que no
// le corresponden, **y una ruta ya dice cosas**: «Nóminas 2026\despidos.xlsx»
// cuenta la mitad de la historia sin abrirse.
//
// El índice sigue siendo **uno solo**: se filtra **al consultar**, no al
// indexar. Un índice por usuario multiplicaría el escaneo por el número de
// usuarios y volvería a contar lo mismo cada vez.
//
// Se pregunta por la **carpeta contenedora** y no por cada archivo. Es lo que
// hace que esto quepa en el presupuesto de latencia: en un resultado de
// doscientas filas hay muchas menos carpetas distintas, y la respuesta de cada
// una se guarda. Un archivo con permisos propios distintos de los de su carpeta
// existe, pero es la excepción, y comprobarlos todos costaría la promesa de
// producto entera.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Who can read what, asked of Windows.
//
// Today the index belongs to the machine and the query does not filter. On a
// machine with several users —RDP, VDI, a shared server— somebody would see
// paths that are not theirs, **and a path already tells you things**.
//
// The index stays a **single one**: filtering happens **at query time**, not at
// index time. Asking about the **containing folder** rather than each file is
// what makes this fit inside the latency budget.
#pragma once

#include <QHash>
#include <QString>

namespace lemon {

// Lo que Windows contesta sobre una carpeta, guardado.
//
// La caché es por carpeta y vive mientras viva Lemon. Se tira entera cuando el
// diario de cambios dice que alguien tocó la seguridad de algo: distinguir qué
// carpeta concreta cambió costaría más que rehacerla, y un cambio de permisos no
// es algo que pase cada minuto.
class QuienPuedeLeer {
public:
    // ¿Puede el usuario que consulta leer lo que hay en esta carpeta?
    //
    // Con la comprobación apagada, siempre que sí: es lo que hace que un equipo
    // de una sola persona no pague por esto.
    bool puedeLeer(const QString& carpeta);

    // Lo de siempre: apagado no cuesta nada.
    void establecerEncendido(bool encendido) { m_encendido = encendido; }
    bool encendido() const { return m_encendido; }

    // Alguien tocó la seguridad de algo. Se tira lo guardado.
    void olvidar();

    // Cuántas respuestas hay guardadas y cuántas veces se acertó. Lo usa la
    // prueba de coste: una caché que no acierta no sirve de nada.
    int cuantasGuardadas() const { return m_dicho.size(); }
    qint64 aciertos() const { return m_aciertos; }
    qint64 preguntas() const { return m_preguntas; }

    // Sin caché, directo a Windows. Es lo que mide la prueba de coste, y lo que
    // usa quien no quiera guardar nada.
    static bool preguntarleAWindows(const QString& carpeta);

private:
    QHash<QString, bool> m_dicho;
    bool m_encendido = false;
    qint64 m_aciertos = 0;
    qint64 m_preguntas = 0;
};

}  // namespace lemon
