// Lo que se adjunta a un paso, y lo que nunca se adjunta.
//
// ── por qué esto es la mitad del producto ───────────────────────────────────
//
// Lo que ninguna herramienta de navegador da (`Docs/LemonPie.md` §6). Un
// Playwright te dice si el clic funcionó; no te dice qué había en la base antes
// y después, ni te lo deja adjunto en el paso donde pasó.
//
// Y va **en el orden en que se produjo**, no agrupada por tipo. Una consulta
// antes de la acción y otra después cuentan una historia; separadas en dos
// secciones, no cuentan nada.
//
// ── las dos cosas que no se negocian ────────────────────────────────────────
//
// **Las credenciales no se adjuntan nunca.** Ni en la consulta, ni en el
// resultado, ni en una cabecera. Y no se confía en que quien escribe la macro
// se acuerde: se enmascara aquí, antes de guardar, y el enmascarado es lo que
// más pruebas tiene de este archivo.
//
// **Hay tope de filas.** Una evidencia con cuarenta mil filas no la abre nadie,
// y además hace un reporte de cien megas. Se corta, y se dice cuántas quedaron
// fuera — callarlo sería enseñar veinte filas de cuarenta mil como si fueran
// todas.
//
// ── y por qué el adjuntado automático viene apagado ─────────────────────────
//
// Adjuntar toda consulta hecha dentro de un paso es lo que se quiere casi
// siempre en una suite de QA. Pero por ahí pasan datos de clientes, así que
// encenderlo es una decisión de quien monta la suite y no algo que ocurra por
// descuido.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What gets attached to a step, and what never does.
//
// This is what no browser tool gives you. Playwright tells you whether the click
// worked; it does not tell you what was in the database before and after, nor
// leave it attached to the step where it happened.
//
// And it goes in the order it was produced, not grouped by type: a query before
// the action and another after tell a story; split into two sections they tell
// nothing.
//
// Credentials are never attached — and that is not left to whoever writes the
// macro remembering: it is masked here, before saving. There is a row cap, and
// what was left out is stated: showing twenty rows out of forty thousand as if
// they were all of them is worse than showing none.
#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QString>
#include <QStringList>

namespace lemon {

enum class ClaseDeEvidencia {
    Nota,        // una frase de quien escribió el caso
    Consulta,    // la consulta tal como se mandó, y su resultado
    Tabla,       // filas que ya se tenían
    Json,        // una respuesta de servicio
    Captura,     // una imagen
    Archivo,     // algo que se descargó
    Peticion,    // una petición HTTP y su respuesta
};

struct UnaEvidencia {
    ClaseDeEvidencia clase = ClaseDeEvidencia::Nota;
    QString titulo;
    // El texto: la nota, la consulta con sus parámetros ya puestos, el JSON.
    QString texto;
    QStringList columnas;
    QJsonArray filas;
    QByteArray datos;         // la imagen o el archivo
    QString comoSeLlama;      // el nombre del archivo, si lo tiene
    // Cuántas filas se quedaron fuera por el tope. Cero es «están todas», y esa
    // diferencia tiene que verse en el reporte.
    int filasQueSobraron = 0;
};

// ── el enmascarado ──────────────────────────────────────────────────────────
//
// Lo que hay que tapar no se adivina: se declara. `Credenciales` sabe qué
// valores resolvió una macro, y esos son los que no pueden salir.

// Tapa cada uno de los secretos allá donde aparezca. Devuelve el texto ya
// tapado.
//
// **Se tapa por valor y no por nombre** a propósito: quien escribe la macro
// puede llamar a su token como quiera, pero el valor que viajó es uno solo, y
// es el que no puede quedar escrito.
QString enmascarar(const QString& texto, const QStringList& secretos);

// Lo mismo para unas cabeceras: las de autenticación se tapan por su nombre,
// además de por valor. Una cabecera `Authorization` lleva el secreto aunque
// nadie lo haya declarado como tal.
QString enmascararCabecera(const QString& nombre, const QString& valor,
                           const QStringList& secretos);

// Si el nombre de una cabecera es de las que llevan credenciales.
bool esCabeceraDeAutenticacion(const QString& nombre);

// ── el recolector ───────────────────────────────────────────────────────────

class Evidencias {
public:
    Evidencias();

    // Los valores que no pueden salir. Se ponen una vez, al arrancar el caso.
    void loQueNoPuedeSalir(const QStringList& secretos);

    // El tope de filas por evidencia. Doscientas de fábrica: es lo que alguien
    // llega a mirar, y lo que cabe en una página del reporte.
    void establecerTopeDeFilas(int cuantas);
    int topeDeFilas() const { return m_topeDeFilas; }

    // Si toda consulta hecha dentro de un paso se adjunta sola. **Apagado de
    // fábrica**: por ahí pasan datos de clientes.
    void adjuntarLasConsultasSolas(bool si) { m_solas = si; }
    bool seAdjuntanSolas() const { return m_solas; }

    void nota(const QString& que);
    void consulta(const QString& contraQue, const QString& sql,
                  const QStringList& columnas, const QJsonArray& filas);
    void tabla(const QString& titulo, const QStringList& columnas, const QJsonArray& filas);
    void json(const QString& titulo, const QString& cuerpo);
    void captura(const QString& titulo, const QByteArray& png);
    void archivo(const QString& titulo, const QString& comoSeLlama,
                 const QByteArray& datos);
    void peticion(const QString& titulo, const QString& que);

    const QList<UnaEvidencia>& todas() const { return m_todas; }
    void olvidarlas() { m_todas.clear(); }
    QList<UnaEvidencia> llevarselas();

private:
    void anotar(UnaEvidencia una);
    QJsonArray recortar(const QJsonArray& filas, int* sobraron) const;

    QList<UnaEvidencia> m_todas;
    QStringList m_secretos;
    int m_topeDeFilas = 200;
    bool m_solas = false;
};

}  // namespace lemon
