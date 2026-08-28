// Las piezas de la sesión de comandos: la barra de progreso, el bloque de un
// comando con su salida, y el coloreado del texto.
#pragma once

#include <QWidget>

#include "lemon/PuentePowerShell.h"
#include "lemon/Theme.h"

namespace lemon {

// ── colorear ────────────────────────────────────────────────────────────────
//
// Los verbos de PowerShell en azul, las opciones y las variables en amarillo.
// No es un analizador: es lo justo para que un comando se lea de un vistazo.
struct TrozoColoreado {
    int desde = 0;
    int largo = 0;
    bool esVerbo = false;   // Get-Service, New-Item…
    bool esDetalle = false; // -Recurse, $ruta
};

QList<TrozoColoreado> colorearComando(const QString& texto);

// ── la barra de progreso ────────────────────────────────────────────────────
//
// Lo que PowerShell cuenta con `Write-Progress`, y también lo que las
// herramientas de fuera dibujan con texto. Las barras que cuelgan de otra se
// pintan más adentro.
class BarraDeProgreso : public QWidget {
    Q_OBJECT

public:
    explicit BarraDeProgreso(QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);
    void establecer(const Barra& barra, int nivel);
    const Barra& barra() const { return m_barra; }

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    Tema m_tema = Tema::oscuro();
    Barra m_barra;
    int m_nivel = 0;
};

// ── el bloque de un comando ─────────────────────────────────────────────────
//
// El comando que se pidió, lo que fue contestando, sus barras mientras duran,
// y al final cuánto tardó.
class BloqueComando : public QWidget {
    Q_OBJECT

public:
    BloqueComando(qint64 id, const QString& comando, QWidget* padre = nullptr);

    qint64 id() const { return m_id; }

    void aplicarTema(const Tema& t);
    void anadirLinea(Corriente flujo, const QString& texto);
    void actualizarProgreso(const Barra& barra, bool fin);
    void acabar(int codigo, qint64 ms, bool cancelado);
    bool acabado() const { return m_acabado; }

    // El comando y lo que contestó, en texto liso, para llevárselo a otro
    // sitio. Sin colores ni barras: lo que se pega en otra ventana.
    QString textoPlano() const;

    int heightForWidth(int ancho) const override;
    bool hasHeightForWidth() const override { return true; }
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    struct Linea {
        Corriente flujo = Corriente::Salida;
        QString texto;
    };

    void recolocar();
    int altoDelTexto(int ancho) const;
    static int altoDeUnaLinea(const QString& texto, int util);
    static int anchoUtil(int ancho);
    QColor colorDe(Corriente f) const;

    Tema m_tema = Tema::oscuro();
    qint64 m_id = 0;
    QString m_comando;
    QList<Linea> m_lineas;
    // La última línea "reescrita" se sustituye en vez de acumularse: es un
    // programa dibujando encima de sí mismo.
    bool m_ultimaEsReescrita = false;
    // Lo que mide el texto ahora mismo, y para que ancho se midio. Asi una
    // linea nueva solo se mide a si misma.
    mutable int m_altoMedido = 0;
    mutable int m_utilMedido = -1;

    QList<BarraDeProgreso*> m_barras;

    bool m_acabado = false;
    int m_codigo = 0;
    qint64 m_ms = 0;
    bool m_cancelado = false;
};

}  // namespace lemon
