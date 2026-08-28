// Un árbol de datos, aplanado en filas.
//
// **El árbol es la lista.** No es un visor nuevo: una respuesta de una API o
// las filas de una consulta se enseñan en la misma lista de siempre, un nivel
// por fila, plegable con las flechas. Escribir en la barra filtra, como filtra
// los resultados.
//
// Toda la parte difícil está aquí y no en el widget, a propósito: aplanar,
// plegar, filtrar y cortar los arreglos largos son cuatro cosas con esquinas, y
// dentro de una ventana solo se pueden probar levantando la ventana. Aquí se
// prueban con una tabla de entrada y otra de salida.
//
// ── lo que no hace ──────────────────────────────────────────────────────────
//
// **No guarda la respuesta entera.** Una de cuatrocientos megas no cabe en la
// ventana y no tiene por qué: quien la trae la deja en un archivo temporal y le
// da a esto lo que quepa. Aquí solo viven los nodos que se ven.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// A data tree, flattened into rows.
//
// **The tree is the list.** Not a new viewer: an API response or a query's rows
// are shown in the same list as always, one level per row, folded with the
// arrows. Typing in the bar filters it, as it filters results.
//
// All the hard part lives here and not in the widget, on purpose: flattening,
// folding, filtering and cutting long arrays are four things with corners, and
// inside a window they can only be tested by raising the window.
#pragma once

#include <QJsonValue>
#include <QString>
#include <QStringList>
#include <QVector>

namespace lemon {

class ArbolDeDatos {
public:
    struct Nodo {
        int nivel = 0;          // a qué profundidad va, para la sangría
        QString clave;          // el nombre del campo, o `[3]` en un arreglo
        QString valor;          // lo que dice, ya en texto
        QString ruta;           // `datos.clientes[2].nombre`, para copiarla
        bool tieneHijos = false;
        bool plegado = false;
        int cuantosDentro = 0;  // cuántos hijos directos, para «· 12»
    };

    // Cuántos elementos de un arreglo se enseñan antes de cortar. Los largos se
    // cortan **diciendo cuántos quedan**: una lista de cien mil elementos no se
    // lee, y pintarla entera es congelar la ventana por nada.
    static constexpr int kCuantosDeUnArreglo = 200;

    // Monta el árbol desde un JSON cualquiera. `raiz` es cómo se llama lo de
    // arriba del todo —«response», «rows»…—.
    void poner(const QJsonValue& que, const QString& raiz = QString());
    void limpiar();

    bool vacio() const { return m_todos.isEmpty(); }

    // Las filas que se ven ahora mismo: sin lo plegado y sin lo que el filtro
    // deja fuera.
    const QVector<Nodo>& loQueSeVe() const { return m_visibles; }
    int cuantosEnTotal() const { return int(m_todos.size()); }

    // Plegar y desplegar. `n` es un índice de `loQueSeVe()`.
    //
    // Devuelve si cambió algo: pulsar la flecha sobre una hoja no es un fallo,
    // pero tampoco tiene que redibujar nada.
    bool plegar(int n, bool plegado);
    bool alternar(int n);

    // Filtrar por lo que se escriba. Un nodo entra si su clave o su valor lo
    // llevan; **y entran también sus padres**, porque una rama suelta sin de
    // dónde cuelga no dice nada.
    void filtrar(const QString& texto);
    QString filtro() const { return m_filtro; }

    // Lo que se copia de un nodo: su valor, o la rama entera si tiene hijos.
    QString comoTexto(int n) const;

    // Y todo lo que hay, de una vez.
    //
    // **Si lo que hay es una tabla, sale como tabla**: una linea con los nombres
    // de las columnas y una linea por fila, separadas por tabuladores. Eso es lo
    // que entiende una hoja de calculo al pegarlo, y una respuesta de una
    // consulta acaba en una hoja de calculo mas veces que en ningun otro sitio.
    //
    // Lo que no es una tabla —la respuesta de una API, con sus objetos dentro de
    // objetos— sale como se ve: con su sangria. Fingir columnas donde no las hay
    // seria inventarse una forma que el dato no tiene.
    //
    // Sale **entero**, este plegado o no: lo que se pliega es para poder mirar,
    // y quien copia la respuesta la quiere completa.
    QString todoComoTexto() const;

    // Si lo de dentro es una tabla: un arreglo de filas con las mismas columnas.
    bool esUnaTabla() const;

    // En que nivel estan las filas: el primer nodo cuyos hijos son todos
    // hojas. -1 si no hay ninguno.
    int nivelDeLasFilas() const;

private:
    // Las columnas de la fila que empieza en ese indice de `m_todos`.
    QStringList columnasDe(int i) const;

    void meter(const QJsonValue& que, const QString& clave, const QString& ruta,
               int nivel);
    void rehacerLoVisible();

    QVector<Nodo> m_todos;
    QVector<Nodo> m_visibles;
    QVector<int> m_deDondeSale;   // por cada visible, su índice en `m_todos`
    QString m_filtro;
};

}  // namespace lemon
