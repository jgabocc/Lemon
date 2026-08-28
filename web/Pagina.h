// Una pestaña, y todo lo que se le puede pedir.
//
// ── qué hay aquí y qué no ───────────────────────────────────────────────────
//
// Aquí están los verbos de `Docs/LemonPie.md` §8: navegar, esperar, actuar,
// desplegables, desplazar, leer, estado del navegador, marcos y capturar. Lo
// que **no** hay es ninguna decisión sobre qué elemento: eso lo dice el plan
// que llega de `lemon/Selectores.h`, y lo ejecuta el guion de
// `GuionDeBusqueda.h` dentro de la página.
//
// ── las dos reglas que valen para todos ─────────────────────────────────────
//
// 1. **Todo verbo que actúa espera implícitamente** a que el elemento exista,
//    se vea y se pueda usar, y lo desplaza a la vista. Sin eso, la gente
//    escribe `wait` y `scroll_to` antes de cada clic y la macro se vuelve
//    ilegible.
// 2. **Un selector que no encuentra nada falla el paso**, diciendo qué se buscó
//    y cómo se interpretó. Y si encuentra varios y el verbo esperaba uno, falla
//    también, diciendo cuántos. Actuar sobre el primero en silencio es el fallo
//    que aparece seis meses después, cuando alguien añade una fila.
//
// ── por qué el ratón y el teclado son de verdad ─────────────────────────────
//
// Hacer clic llamando a `element.click()` desde JavaScript es más fácil y es
// menos cierto: no pasa por encima del elemento, no lo enfoca, y no lo ve un
// manejador que escuche el ratón. Aquí el clic va por `Input.dispatchMouseEvent`
// a las coordenadas del elemento, y escribir va tecla a tecla — que es lo que
// necesitan la mitad de los formularios que se prueban.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// A tab, and everything that can be asked of it.
//
// The verbs of `Docs/LemonPie.md` §8. What is *not* here is any decision about
// which element: that comes as a plan from `lemon/Selectores.h` and is executed
// by the script in `GuionDeBusqueda.h` inside the page.
//
// Every acting verb waits implicitly for the element to exist, be visible and be
// usable, and scrolls it into view. A selector that finds nothing fails the step,
// saying what was searched and how it was read; one that finds several where one
// was expected fails too, saying how many.
//
// Clicks go through real mouse events and typing goes key by key: calling
// `element.click()` from JavaScript is easier and less true.
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include "Navegador.h"
#include "lemon/Selectores.h"

namespace lemon {

class Pagina {
public:
    Pagina(Navegador* navegador, const Pestana& pestana);

    const Pestana& pestana() const { return m_pestana; }

    // Enciende lo que hace falta y mete el guion de búsqueda. Se llama una vez;
    // el guion se vuelve a meter solo en cada página nueva.
    bool preparar(QString* porque);

    // Cuánto se espera de fábrica a que algo aparezca. Diez segundos: una
    // aplicación de una sola página tarda de verdad, y un tope corto convierte
    // un equipo cargado en un fallo de la suite.
    void establecerEspera(int ms);
    int espera() const { return m_esperaMs; }

    // ── navegar ─────────────────────────────────────────────────────────────
    bool ir(const QString& url, QString* porque);
    bool atras(QString* porque);
    bool adelante(QString* porque);
    bool recargar(QString* porque);
    bool url(QString* fuera, QString* porque);
    bool titulo(QString* fuera, QString* porque);

    // ── esperar ─────────────────────────────────────────────────────────────
    //
    // `esperar` espera a una condición, **nunca duerme**. Es la lección de la
    // fase T1: una suite con esperas fijas falla en la máquina de otro.
    bool esperar(const Selector& cual, QString* porque, int ms = 0);
    bool esperarQueSeVaya(const Selector& cual, QString* porque, int ms = 0);
    bool esperarLaUrl(const QString& trozo, QString* porque, int ms = 0);
    // Y a que la red se calme, que es lo que hace falta en una aplicación de
    // una sola página, donde el `wait` de un selector llega antes que los datos.
    bool esperarQuieta(QString* porque, int ms = 0);

    // ── actuar ──────────────────────────────────────────────────────────────
    bool clic(const Selector& cual, QString* porque);
    bool clicDoble(const Selector& cual, QString* porque);
    bool clicDerecho(const Selector& cual, QString* porque);
    bool encimaDe(const Selector& cual, QString* porque);
    bool escribir(const Selector& cual, const QString& texto, QString* porque);
    bool limpiar(const Selector& cual, QString* porque);
    bool marcar(const Selector& cual, bool si, QString* porque);
    // Una tecla al elemento con el foco: Enter, Tab, Escape, las flechas. Sin
    // esto no se prueba un formulario que se envía con Enter.
    bool tecla(const QString& cual, QString* porque);

    // ── desplegables ────────────────────────────────────────────────────────
    //
    // Las tres formas de elegir no son intercambiables: por `value` es lo
    // estable pero suele ser un identificador que nadie escribe en un caso; por
    // texto es lo que dice el caso —«elegir Venezuela»—; por posición, solo
    // para lo que de verdad es posicional.
    bool elegirPorValor(const Selector& cual, const QString& valor, QString* porque);
    bool elegirPorTexto(const Selector& cual, const QString& texto, QString* porque);
    bool elegirPorPosicion(const Selector& cual, int n, QString* porque);
    bool elegirVarios(const Selector& cual, const QStringList& valores, QString* porque);
    bool desElegir(const Selector& cual, const QString& valor, QString* porque);
    bool opcionesDe(const Selector& cual, QJsonArray* fuera, QString* porque);
    bool loElegido(const Selector& cual, QJsonArray* fuera, QString* porque);

    // ── desplazar ───────────────────────────────────────────────────────────
    bool desplazarA(const Selector& cual, QString* porque);
    bool desplazar(int x, int y, QString* porque);
    bool desplazarAlFinal(QString* porque);

    // ── leer ────────────────────────────────────────────────────────────────
    bool texto(const Selector& cual, QString* fuera, QString* porque);
    bool valor(const Selector& cual, QString* fuera, QString* porque);
    bool atributo(const Selector& cual, const QString& nombre, QString* fuera,
                  QString* porque);
    bool cuantos(const Selector& cual, int* fuera, QString* porque);
    bool existe(const Selector& cual, bool* fuera, QString* porque);
    bool seVe(const Selector& cual, bool* fuera, QString* porque);
    // La lista con el texto de todas las coincidencias. Es lo que hace falta
    // para verificar una tabla sin escribir un bucle de índices.
    bool todosLosTextos(const Selector& cual, QStringList* fuera, QString* porque);

    // La salida de emergencia, como `run` en las macros. **Lo que hace queda en
    // el reporte**, para que se vea qué se hizo fuera del vocabulario.
    bool evaluar(const QString& javascript, QJsonValue* fuera, QString* porque);

    // ── estado del navegador ────────────────────────────────────────────────
    //
    // Inyectar una cookie de sesión es lo que permite saltarse el login en los
    // otros veinte casos. Sin esto, cada caso paga tres pasos de autenticación
    // y la suite tarda el triple.
    bool ponerCookie(const QString& nombre, const QString& valor, const QString& dominio,
                     QString* porque);
    bool leerCookie(const QString& nombre, QString* fuera, QString* porque);
    bool borrarLasCookies(QString* porque);
    bool guardar(const QString& clave, const QString& valor, QString* porque);
    bool leerLoGuardado(const QString& clave, QString* fuera, QString* porque);
    bool borrarLoGuardado(QString* porque);
    bool ponerCabecera(const QString& nombre, const QString& valor, QString* porque);
    bool ponerVentana(int ancho, int alto, QString* porque);

    // ── marcos ──────────────────────────────────────────────────────────────
    //
    // Solo del mismo origen. Uno de otro origen no deja mirar dentro, y eso se
    // dice en vez de devolver «no está», que es lo que parecería.
    bool entrarEnMarco(const Selector& cual, QString* porque);
    bool volverAlMarcoPrincipal(QString* porque);

    // ── diálogos del navegador ──────────────────────────────────────────────
    //
    // Se decide **de antemano** qué pasa con un `alert`, un `confirm` o un
    // `prompt`. Sin declararlo, un diálogo nativo cuelga la sesión, y es de los
    // fallos que cuestan una tarde de encontrar.
    void decidirQueHacerConLosDialogos(bool aceptar, const QString& queEscribir);

    // ── capturar ────────────────────────────────────────────────────────────
    bool captura(QByteArray* fuera, QString* porque);
    bool capturaEntera(QByteArray* fuera, QString* porque);
    bool capturaDe(const Selector& cual, QByteArray* fuera, QString* porque);
    bool comoPdf(QByteArray* fuera, QString* porque);

private:
    // La puerta al guion de búsqueda. Devuelve lo que contestó `__lemon.op`.
    bool operar(const Selector& cual, const QString& que, const QJsonObject& con,
                QJsonObject* fuera, QString* porque);

    // Lo que hacen todos los verbos que actúan: esperar a que se pueda, y
    // dejar el centro del elemento en `x` e `y`.
    bool prepararElElemento(const Selector& cual, double* x, double* y, QString* porque);

    bool unClic(const Selector& cual, const QString& boton, int veces, QString* porque);
    bool correr(const QString& javascript, QJsonValue* fuera, QString* porque);
    void meterElGuion();

    Navegador* m_navegador = nullptr;
    Pestana m_pestana;
    int m_esperaMs = 10000;
};

}  // namespace lemon
