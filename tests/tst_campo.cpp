// La barra cuando se le pide algo de una clase: qué deja escribir y qué no.
//
// **Se teclea de verdad**, tecla a tecla, porque lo que se comprueba es
// exactamente eso: que la tecla no llegue a escribir. Comprobar el texto
// después no diría nada de lo que se quiere saber.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The bar when it is asked for a particular kind of answer: what it lets you
// type and what it does not.
//
// Keys are really sent, one by one, because that is exactly what is being
// checked: that the key does not get to write.
#include <QApplication>
#include <QClipboard>
#include <QKeyEvent>
#include <QMimeData>
#include <QtTest>

#include "CampoBusqueda.h"
#include "prueba.h"

using namespace lemon;

class PruebaCampo : public QObject {
    Q_OBJECT

private slots:

    // ── la barra no deja escribir lo que no vale ──────────────────────────
    //
    // Comprobar al aceptar funciona, pero deja escribir «cincuenta euros»
    // entero para decir al final que no. Lo que se pide es que **la letra no
    // llegue a entrar**, como en cualquier casilla que pide una cifra.
    //
    // Se teclea de verdad, tecla a tecla, porque lo que se comprueba es
    // exactamente eso: que la tecla no escribe.
    void unaLetraNoEntraDondeSePideUnNumero() {
        CampoBusqueda campo;
        campo.establecerQueSeAdmite(ClaseDeRespuesta::Numero);

        for (const QChar c : QStringLiteral("12a,5x")) {
            QKeyEvent tecla(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
            QApplication::sendEvent(&campo, &tecla);
        }
        QCOMPARE(campo.text(), QStringLiteral("12,5"));
    }

    // Y lo que va a medias sí se escribe: un número se teclea cifra a cifra, y
    // «1,» no es un número todavía. Sin esto la coma no se podría poner nunca y
    // no habría forma de llegar a un decimal.
    void loQueVaAMediasSeEscribe() {
        CampoBusqueda campo;
        campo.establecerQueSeAdmite(ClaseDeRespuesta::Numero);

        for (const QChar c : QStringLiteral("-1,")) {
            QKeyEvent tecla(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
            QApplication::sendEvent(&campo, &tecla);
        }
        QCOMPARE(campo.text(), QStringLiteral("-1,"));

        // Pero un segundo separador ya no lleva a ninguna parte.
        QKeyEvent otra(QEvent::KeyPress, 0, Qt::NoModifier, QStringLiteral(","));
        QApplication::sendEvent(&campo, &otra);
        QCOMPARE(campo.text(), QStringLiteral("-1,"));
    }

    // **El separador es el que quiera quien escribe.** Aquí se escribe con coma
    // y en otros sitios con punto; obligar a una de las dos formas es hacer que
    // media oficina teclee algo que su teclado no pone donde espera.
    void laComaYElPuntoValenLosDos() {
        for (const QChar cual : {QLatin1Char(','), QLatin1Char('.')}) {
            CampoBusqueda campo;
            campo.establecerQueSeAdmite(ClaseDeRespuesta::Numero);
            for (const QChar c : QStringLiteral("3") + QString(cual) + QStringLiteral("5")) {
                QKeyEvent tecla(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
                QApplication::sendEvent(&campo, &tecla);
            }
            QCOMPARE(campo.text(), QStringLiteral("3") + QString(cual)
                                       + QStringLiteral("5"));
        }
    }

    void unEnteroNoAdmiteNiSiquieraLaComa() {
        CampoBusqueda campo;
        campo.establecerQueSeAdmite(ClaseDeRespuesta::Entero);
        for (const QChar c : QStringLiteral("7,5")) {
            QKeyEvent tecla(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
            QApplication::sendEvent(&campo, &tecla);
        }
        QCOMPARE(campo.text(), QStringLiteral("75"));
    }

    // Y pegar pasa por el mismo filtro: si no, la comprobación se salta con
    // Ctrl+V, que es lo primero que hace cualquiera.
    void pegarPasaPorElMismoFiltro() {
        CampoBusqueda campo;
        campo.establecerQueSeAdmite(ClaseDeRespuesta::Numero);

        QMimeData* malo = new QMimeData;
        malo->setText(QStringLiteral("cincuenta"));
        QApplication::clipboard()->setMimeData(malo);
        campo.paste();
        QCOMPARE(campo.text(), QString());

        QMimeData* bueno = new QMimeData;
        bueno->setText(QStringLiteral("50,25"));
        QApplication::clipboard()->setMimeData(bueno);
        campo.paste();
        QCOMPARE(campo.text(), QStringLiteral("50,25"));
    }

    // Y sin pedir clase, la barra es la barra: se escribe lo que sea.
    void sinPedirClaseSeEscribeLoQueSea() {
        CampoBusqueda campo;
        for (const QChar c : QStringLiteral("a1,-/z")) {
            QKeyEvent tecla(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
            QApplication::sendEvent(&campo, &tecla);
        }
        QCOMPARE(campo.text(), QStringLiteral("a1,-/z"));
    }
};

LEMON_PRUEBA(PruebaCampo);

#include "tst_campo.moc"
