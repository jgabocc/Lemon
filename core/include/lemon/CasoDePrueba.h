// Un caso de prueba mientras corre: sus pasos, y qué acabó pasando en cada uno.
//
// ── por qué el paso es una unidad y no un comentario ────────────────────────
//
// En un guion suelto, «paso 3» es una frase que alguien escribió. Aquí el paso
// **envuelve una función** (`Docs/LemonPie.md` §4), y de ahí salen gratis tres
// cosas que un guion no puede dar: el tiempo de cada uno, el momento exacto en
// que hay que capturar la pantalla, y —la que de verdad separa una herramienta
// de QA de un script— que **un paso que falla no tumba el resto**.
//
// Un reporte que muere en el tercero enseña tres pasos de diez. Uno que sigue
// enseña los diez, con uno en rojo, y eso es lo que se puede mandar.
//
// ── por qué esto vive en el núcleo y sin navegador delante ──────────────────
//
// Todo lo que decide aquí es contabilidad: si el esperado llegó antes o después
// de actuar, si un paso blando deja seguir, de dónde sale el real cuando nadie
// lo declaró. Nada de eso necesita una página abierta, y meterlo dentro del
// proceso del navegador escondería la parte que decide detrás de la que tarda.
//
// ── y por qué no se inventa un real ─────────────────────────────────────────
//
// Un paso sin aserción y sin `actual` es un paso de preparación, y sale marcado
// como tal —no como aprobado— (§4). La tentación de contarlo como verde es
// exactamente lo que convierte un reporte en algo que nadie se cree: cuarenta
// pasos en verde de los que treinta no comprobaron nada.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// A test case while it runs: its steps, and what ended up happening in each.
//
// In a loose script, "step 3" is a sentence somebody wrote. Here the step
// **wraps a function** (`Docs/LemonPie.md` §4), and three things come out of
// that for free: the timing of each one, the exact moment to capture the screen,
// and — the one that really separates a QA tool from a script — that **a step
// that fails does not bring down the rest**.
//
// A report that dies at the third shows three steps out of ten. One that carries
// on shows ten, with one in red, and that is the one you can send.
//
// And it does not invent an actual: a step with no assertion and no `actual` is a
// setup step, and it is marked as such — not as passed.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "lemon/Evidencia.h"

namespace lemon {

// Cómo acabó un paso. Cuatro estados y no dos, porque «no ejecutado» y
// «preparación» son cosas distintas de «pasó» y contarlas como verde es mentir
// por omisión.
enum class ComoAcabo {
    Bien,          // comprobó algo y cuadró
    Mal,           // comprobó algo y no cuadró
    Preparacion,   // no comprobó nada: preparó el terreno
    NoSeEjecuto,   // un paso duro falló antes y este no llegó a correr
};

// Lo que se dice de un estado en el reporte. Una palabra, en el idioma de quien
// mira.
QString nombreDeComoAcabo(ComoAcabo cual);

// Lo que declara `case({...})` arriba del archivo. Sin esto el reporte no sirve
// como evidencia: nadie puede rastrear qué se probó ni contra qué requisito.
struct DatosDelCaso {
    QString id;       // TC-A07
    QString titulo;   // lo único que no es opcional
    QString modulo;
    QString ticket;
};

struct PasoDelCaso {
    QString descripcion;
    QString esperado;
    // Se acumulan en orden: un paso puede llamar a `actual` varias veces y las
    // dos frases cuentan una historia que separada no se entiende.
    QStringList reales;
    ComoAcabo comoAcabo = ComoAcabo::NoSeEjecuto;
    bool blando = false;
    qint64 ms = 0;
    QString porque;        // por qué falló, si falló
    QStringList avisos;    // lo que se hizo al revés y no llega a fallo
    // Lo que se adjuntó, **en el orden en que se produjo** (§7). Agruparla por
    // tipo rompería la historia que cuentan una consulta antes de la acción y
    // otra después.
    QList<UnaEvidencia> evidencias;
};

class CasoDePrueba {
public:
    CasoDePrueba();

    // ── el caso ─────────────────────────────────────────────────────────────

    // `case({...})`. Devuelve false y deja la queja si le falta el título, que
    // es lo único obligatorio (§4).
    bool declarar(const DatosDelCaso& que);
    const DatosDelCaso& datos() const { return m_datos; }
    bool yaSeDeclaro() const { return m_declarado; }
    QString queja() const { return m_queja; }

    // ── el paso ─────────────────────────────────────────────────────────────

    // Abre un paso. **Devuelve false si no hay que ejecutar el cuerpo**: un
    // paso duro falló antes, y este se anota como no ejecutado.
    //
    // Que el paso se anote igual es la mitad del asunto. Un reporte con siete
    // pasos donde el caso tenía diez miente por omisión (§4).
    bool abrirPaso(const QString& descripcion, bool blando = false);

    // `expected(...)`. Va **antes de actuar**: si el esperado se escribe después
    // de ver el resultado, deja de ser una prueba y pasa a ser un registro de lo
    // que ocurrió. Llegar tarde no falla el paso, pero deja aviso (§4).
    void esperar(const QString& que);

    // Lo llama cualquier verbo que actúa sobre la página. Es lo único que sabe
    // decir si el esperado llegó tarde.
    void seActuo();

    // `actual(...)`. Explícito, y manda siempre sobre lo que dejara una
    // aserción.
    void real(const QString& que);

    // Lo que encontró una aserción, pase o falle. Solo la **primera** del paso
    // deja su real, y solo si nadie lo declaró a mano (§4).
    void laAsercionEncontro(const QString& que);

    // Una aserción que no cuadró. El paso queda fallido; si es blando, la macro
    // sigue.
    void fallo(const QString& porque);

    // Cierra el paso con lo que tardó.
    void cerrarPaso(qint64 ms);

    // Adjunta al paso abierto. Si no hay ninguno, se descarta: una evidencia
    // fuera de un paso no tiene dónde salir en el reporte, y guardarla suelta
    // sería enseñarla en un sitio donde nadie sabría de qué habla.
    void adjuntar(const UnaEvidencia& una);
    void adjuntar(const QList<UnaEvidencia>& unas);

    // ── cómo va ─────────────────────────────────────────────────────────────

    // Si un paso duro falló y lo que queda ya no se ejecuta.
    bool hayQueParar() const { return m_hayQueParar; }

    const QList<PasoDelCaso>& pasos() const { return m_pasos; }
    int cuantos(ComoAcabo cual) const;

    // El caso pasa si ningún paso falló. Un paso blando que falla lo suspende
    // igual: blando es sobre seguir, no sobre perdonar (§4).
    bool paso() const;

    qint64 ms() const;

private:
    PasoDelCaso* abierto();

    DatosDelCaso m_datos;
    bool m_declarado = false;
    QString m_queja;

    QList<PasoDelCaso> m_pasos;
    bool m_hayDentro = false;      // hay un paso abierto ahora mismo
    bool m_seActuo = false;        // ...y ya se actuó dentro de él
    bool m_hayReal = false;        // ...y ya tiene un real, de donde sea
    bool m_huboAsercion = false;   // ...y alguna aserción miró algo
    bool m_hayQueParar = false;
};

}  // namespace lemon
