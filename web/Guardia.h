// A dónde puede ir el navegador, y quién lo decide.
//
// ── el problema que resuelve ────────────────────────────────────────────────
//
// Todo el modelo de macros se sostiene en que el intérprete no puede llegar a
// donde no lo dejamos. **Un navegador manejado por una macro tiene manos**
// (`Docs/LemonPie.md` §3): puede ir a cualquier dominio, subir cualquier cosa,
// y autenticarse con lo que tenga a mano.
//
// La respuesta de §3.3 no es pedirle a la macro que se porte bien: es
// **interceptar la navegación**. Si el permiso dice tres dominios, el navegador
// no llega a un cuarto — y no porque la macro no lo pida, sino porque la
// petición no sale.
//
// ── por qué se corta cada petición y no solo la navegación ──────────────────
//
// Porque una página trae mucho más que su dirección. Un `<img>`, una hoja de
// estilo, una llamada a una API desde JavaScript: todo eso sale del navegador
// igual, y todo eso puede llevarse datos fuera. Cortar solo la barra de
// direcciones dejaría abierta la puerta grande y cerrada la pequeña.
//
// ── y por qué la decisión vive aparte de la conexión ────────────────────────
//
// «¿Puede ir a esta dirección?» es una función de un texto y una lista. Se
// prueba con una tabla, y es la que **tiene que estar bien**: un fallo aquí no
// se ve, no da error, y deja pasar exactamente lo que se prometió parar.
//
// La regla de dominios no se escribe otra vez: se llama a `elAnfitrionCasa`, la
// misma que usa el permiso de red. Una regla de seguridad escrita dos veces es
// una regla que un día diverge.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Where the browser may go, and who decides.
//
// A browser driven by a macro has hands: it can reach any domain, upload
// anything. The answer is not to ask the macro to behave — it is to intercept
// navigation. If the permission names three domains, the browser does not reach
// a fourth, because the request does not leave.
//
// Every request, not just navigation: an image, a stylesheet, a fetch from
// JavaScript all leave the browser too, and all of them can carry data out.
//
// "May it go to this address?" is a function of a string and a list. It gets
// tested with a table, and it is the one that has to be right: a hole here is
// silent. The domain rule is not written twice — it calls the same
// `elAnfitrionCasa` the network permission uses.
#pragma once

#include <QString>
#include <QStringList>

namespace lemon {

// Qué se hace con una petición que el navegador está a punto de mandar.
enum class QueHacerConLaPeticion {
    Dejarla,      // el sitio está declarado
    Pararla,      // no lo está
};

class Guardia {
public:
    Guardia();

    // Los sitios que declaró la macro. **Sin lista no pasa nada**: un permiso
    // de navegador sin decir a dónde es un permiso para ir a cualquier sitio, y
    // eso es lo que no se concede.
    void declarar(const QStringList& sitios);
    QStringList declarados() const { return m_sitios; }

    QueHacerConLaPeticion queHagoCon(const QString& url) const;

    // Lo que se le dice a quien escribió la macro. Dice **el sitio y la lista**:
    // sin los dos, quien lo lee no sabe si le falta declarar uno o si escribió
    // mal el que ya tenía.
    QString porQueLaParo(const QString& url) const;

    // Cuántas se han parado. Va al reporte: una suite que corre con veinte
    // peticiones paradas está probando otra cosa de la que cree.
    int cuantasParo() const { return m_paradas; }
    // Y cuántas dejó pasar. **Las dos cifras juntas, siempre**: «paró tres» sin
    // decir de cuántas no dice nada, y una guardia que no ve ninguna petición
    // se lee exactamente igual que una que las deja pasar todas.
    int cuantasDejo() const { return m_dejadas; }
    void anotarQueLaDejo() { ++m_dejadas; }
    QStringList loQueParo() const { return m_loQueParo; }
    void anotarQueLaParo(const QString& url);

    // El anfitrión de una dirección, o vacío si no lo tiene.
    //
    // Público porque es la parte con trampa: lo que decide no es la dirección,
    // es su anfitrión, y sacarlo mal es dejar pasar todo.
    static QString anfitrionDe(const QString& url);

private:
    QStringList m_sitios;
    int m_paradas = 0;
    int m_dejadas = 0;
    QStringList m_loQueParo;   // sin repetir, y con tope: es para leerlo
};

}  // namespace lemon
