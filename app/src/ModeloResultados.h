// La lista, aplanada para poder pintarla.
//
// Los resultados llegan en grupos —Aplicaciones, Carpetas, Archivos— y la
// lista los enseña como una sola columna con cabeceras por el medio. Aquí se
// aplana eso, y se marca qué filas se pueden elegir con el teclado: una
// cabecera no se elige, se salta.
#pragma once

#include <QAbstractListModel>
#include <QList>

#include "ArbolDeDatos.h"
#include "lemon/Buscador.h"

namespace lemon {

class ModeloResultados : public QAbstractListModel {
    Q_OBJECT

public:
    enum class TipoFila {
        Cabecera,   // "Archivos · 12"
        Resultado,  // una cosa del disco o una aplicación
        Web,        // "Buscar «lo que sea» en la web"
        Vacio,      // el texto de cuando no hay nada
        // Un nodo de un árbol de datos: una respuesta de una API o las filas
        // de una consulta. **El árbol es la lista**, no un visor nuevo.
        Nodo,
    };

    struct Fila {
        TipoFila tipo = TipoFila::Resultado;
        QString titulo;      // en las cabeceras y en el texto de vacío
        QString detalle;     // el "· 12 coincidencias · 4,5 MB" de la cabecera
        lemon::Resultado resultado;

        // Lo del árbol, cuando la fila es un nodo.
        int nivel = 0;
        bool tieneHijos = false;
        bool plegado = false;

        bool sePuedeElegir() const { return tipo != TipoFila::Cabecera && tipo != TipoFila::Vacio; }
    };

    enum Papel {
        PapelFila = Qt::UserRole + 1,
    };

    explicit ModeloResultados(QObject* padre = nullptr);

    void establecer(const Resultados& resultados, const QString& consulta);
    // El árbol como lista. `cabecera` es la línea de arriba —código, tiempo y
    // tamaño de una respuesta; filas y tiempo de una consulta—.
    void establecerArbol(const ArbolDeDatos& arbol, const QString& cabecera);
    void limpiar();

    int rowCount(const QModelIndex& padre = QModelIndex()) const override;
    QVariant data(const QModelIndex& indice, int papel) const override;
    Qt::ItemFlags flags(const QModelIndex& indice) const override;

    const Fila& filaEn(int n) const { return m_filas.at(n); }
    bool sePuedeElegir(int n) const;
    // La primera y la última fila que se pueden elegir; -1 si no hay ninguna.
    int primeraElegible() const;
    int ultimaElegible() const;
    // La siguiente elegible a partir de `desde`, saltando cabeceras.
    int siguienteElegible(int desde) const;
    int anteriorElegible(int desde) const;

    QString consulta() const { return m_consulta; }
    bool hayResultados() const;

private:
    QList<Fila> m_filas;
    QString m_consulta;
};

// Formatea un tamaño como en la maqueta: "2,1 MB", "880 KB", "1,4 GB".
QString comoTamano(qint64 bytes);
// Y una fecha como "hace 2 h", "ayer", "12/08/2026".
QString comoFecha(const QDateTime& cuando);
// Y un número con sus separadores: "1 284 617".
QString comoNumero(qint64 n);

}  // namespace lemon
