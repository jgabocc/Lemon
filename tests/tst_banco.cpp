// El banco de pruebas, probado.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Aquí hay algo más: **un banco que nunca se ha visto detectar una regresión no
// ha demostrado que detecte regresiones**. Por eso una de estas pruebas le mete
// una lentitud a propósito y comprueba que la caza.
//
// Y la otra que decide si el banco sirve: **la misma ejecución dos veces
// seguidas tiene que dar cifras parecidas**. Si no, el banco no mide: cuenta.
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "Banco.h"
#include "GeneradorDeRutas.h"
#include "ReporteDelBanco.h"
#include "prueba.h"

using namespace lemon;

namespace {

// Un trabajo de mentira que cuesta algo de verdad y siempre lo mismo: sumar.
// Dormir no vale —el reloj del sistema tiene su propio grano y la medida
// oscilaría por eso, no por el banco—.
double sumarUnRato(int cuantas) {
    volatile double x = 0;
    for (int n = 0; n < cuantas; ++n) x += double(n % 97) * 1.0001;
    return double(x);
}

}  // namespace

class PruebaBanco : public QObject {
    Q_OBJECT

private slots:
    void init() {
        m_anterior = qgetenv("LEMON_DATA_DIR");
        QVERIFY(m_dir.isValid());
        const QString sub = m_dir.filePath(
            QStringLiteral("b%1").arg(QDateTime::currentMSecsSinceEpoch()));
        QVERIFY(QDir().mkpath(sub));
        qputenv("LEMON_DATA_DIR", sub.toLocal8Bit());
    }
    void cleanup() {
        Banco::ponerUnaLentitud(0);
        qputenv("LEMON_DATA_DIR", m_anterior);
    }

    // ── lo que mide ─────────────────────────────────────────────────────

    // **Mediana y peor caso, nunca la media.** La media escondió dos cosas en la
    // prueba del disco: una muestra mala rozando el límite, y una regresión de
    // una de cada cinco que se diluía.
    void mideMedianaYPeorYDiceCuantasMuestras() {
        const Medicion m = Banco::medir(
            QStringLiteral("prueba"), QStringLiteral("sumar"),
            [] { sumarUnRato(200000); }, 7);

        QCOMPARE(m.muestras, 7);
        QVERIFY2(m.mediana > 0, "la mediana salio en cero");
        // El peor no puede ser menor que la mediana: si lo fuera, uno de los dos
        // no es lo que dice ser.
        QVERIFY2(m.peor >= m.mediana, "el peor caso salio por debajo de la mediana");
        // Y las tres cosas, no solo el tiempo: un motor que va rapido quemando un
        // nucleo no va rapido.
        QVERIFY2(m.picoMB > 0, "no se midio la memoria");
    }

    // Sin límite escrito, una cifra es solo una cifra. Con él, es una cifra que
    // se está acercando a algo.
    void loQueRozaSuLimiteSeMarca() {
        Medicion m;
        m.mediana = 26.0;
        m.limite = 30.0;
        QVERIFY2(m.rozando(), "26 de 30 no se marco como rozando");
        QVERIFY(!m.pasado());

        m.mediana = 31.0;
        QVERIFY(m.pasado());

        m.mediana = 10.0;
        QVERIFY2(!m.rozando(), "10 de 30 se marco como rozando");

        // Y sin límite no se marca nada: la mitad de lo que mide el banco no
        // tiene una promesa detrás, y marcarlo todo es no marcar nada.
        m.limite = 0;
        m.mediana = 9999;
        QVERIFY(!m.rozando());
        QVERIFY(!m.pasado());
    }

    // ── la que decide si el banco sirve ─────────────────────────────────
    //
    // **La misma ejecución dos veces seguidas tiene que dar cifras parecidas.**
    // Si no, el banco no mide.
    void dosVueltasSeguidasSeParecen() {
        const auto medir = [] {
            return Banco::medir(QStringLiteral("prueba"), QStringLiteral("sumar"),
                                [] { sumarUnRato(400000); }, 9);
        };

        const Medicion una = medir();
        const Medicion otra = medir();

        QVERIFY(una.mediana > 0 && otra.mediana > 0);
        const double cambio =
            qAbs(otra.mediana - una.mediana) / una.mediana * 100.0;

        // **El umbral, escrito.** Un veinte por ciento entre dos vueltas
        // seguidas del mismo trabajo es lo que se acepta en un equipo que
        // ademas esta haciendo otras cosas; por encima, lo que se mide es el
        // ruido y no el motor.
        QVERIFY2(cambio < 20.0,
                 qPrintable(QStringLiteral("dos vueltas seguidas se llevan un "
                                           "%1 %: %2 ms y %3 ms")
                                .arg(cambio, 0, 'f', 1)
                                .arg(una.mediana, 0, 'f', 3)
                                .arg(otra.mediana, 0, 'f', 3)));
    }

    // ── el canario ──────────────────────────────────────────────────────
    //
    // **Un banco que nunca se ha visto detectar una regresión no ha demostrado
    // que detecte regresiones.** Se le mete una lentitud a propósito, se
    // comprueba que la caza, y se retira.
    void elCanarioCazaUnaLentitudMetidaAProposito() {
        const auto medir = [] {
            return Banco::medir(QStringLiteral("prueba"), QStringLiteral("sumar"),
                                [] { sumarUnRato(200000); }, 5);
        };

        const Medicion sana = medir();

        Banco::ponerUnaLentitud(12);
        const Medicion enferma = medir();
        Banco::ponerUnaLentitud(0);

        QVERIFY2(enferma.mediana > sana.mediana * 2.0,
                 qPrintable(QStringLiteral("la lentitud no se noto: %1 ms contra "
                                           "%2 ms")
                                .arg(enferma.mediana, 0, 'f', 2)
                                .arg(sana.mediana, 0, 'f', 2)));

        // Y **la comparación la señala**, que es lo que de verdad hace falta:
        // ver la cifra alta no sirve si el informe no dice que subió.
        Vuelta antes;
        antes.mediciones = {sana};
        Vuelta ahora;
        ahora.mediciones = {enferma};

        const QString dice = ReporteDelBanco::comoTexto(ahora, antes);
        QVERIFY2(dice.contains(QLatin1Char('+')),
                 qPrintable(QStringLiteral("la comparacion no senalo la subida: %1")
                                .arg(dice)));

        // Y retirada la lentitud, vuelve a lo suyo: si no, el canario habria
        // dejado el banco tocado.
        const Medicion curada = medir();
        QVERIFY2(curada.mediana < enferma.mediana / 2.0,
                 "quitar la lentitud no devolvio las cifras a su sitio");
    }

    // ── el generador ────────────────────────────────────────────────────
    //
    // **De esto depende todo lo demás.** Si el disco de mentira no se parece al
    // de verdad, todas las cifras de arriba miden otra cosa. El generador
    // anterior decía 15,5 ms donde el real daba 30: no era «hay más datos», eran
    // otros datos.
    void elDiscoDeMentiraSeParaceAlDeVerdad() {
        const pruebas::Forma mio = pruebas::formaDe(pruebas::generarDisco(120000));
        const pruebas::Forma suyo = pruebas::formaDeUnDiscoDeVerdad();
        const double parecido = pruebas::cuantoSeParecen(mio, suyo);

        // **Se toma lo peor de los cinco, no la media**: parecerse en cuatro
        // cosas de cinco no sirve si la quinta es la que decide el coste.
        QVERIFY2(parecido > 0.80,
                 qPrintable(QStringLiteral("el disco de mentira solo se parece "
                                           "al de verdad un %1 %")
                                .arg(parecido * 100.0, 0, 'f', 0)));
    }

    // Con la misma semilla, el mismo disco. Una medición que cambia de datos
    // entre una vuelta y otra no compara nada.
    void lamismaSemillaDaElMismoDisco() {
        const QList<Entrada> una = pruebas::generarDisco(5000, 7);
        const QList<Entrada> otra = pruebas::generarDisco(5000, 7);
        QCOMPARE(una.size(), otra.size());
        QCOMPARE(una.first().ruta, otra.first().ruta);
        QCOMPARE(una.last().ruta, otra.last().ruta);

        // Y con otra semilla, otro disco: si no, la semilla no hace nada.
        const QList<Entrada> tercera = pruebas::generarDisco(5000, 99);
        QVERIFY2(tercera.first().ruta != una.first().ruta,
                 "la semilla no cambia nada");
    }

    // ── un módulo nuevo aparece solo ────────────────────────────────────
    void unModuloNuevoApareceSolo() {
        const QStringList antes = Banco::modulos();
        QVERIFY2(!antes.isEmpty(),
                 "no hay ni un modulo registrado: el enlazador se los comio");
        QVERIFY2(!antes.contains(QStringLiteral("inventado")),
                 "ya habia un modulo llamado inventado");

        Banco::registrar(QStringLiteral("inventado"), [] {
            Medicion m;
            m.modulo = QStringLiteral("inventado");
            m.que = QStringLiteral("nada");
            m.muestras = 1;
            return QList<Medicion>{m};
        });

        QVERIFY2(Banco::modulos().contains(QStringLiteral("inventado")),
                 "el modulo nuevo no aparecio");

        // Y corre cuando se le pide **solo a el**: la separacion por motor es
        // para poder mirar uno sin el ruido de los demas.
        const Vuelta v = Banco::correr(QStringLiteral("inventado"));
        QCOMPARE(v.mediciones.size(), 1);
        QCOMPARE(v.mediciones.first().modulo, QStringLiteral("inventado"));
    }

    // Y los ocho motores del encargo estan, no solo alguno.
    void estanLosModulosQueTienenQueEstar() {
        const QStringList hay = Banco::modulos();
        for (const char* cual : {"indice", "busqueda", "contenido", "patrones",
                                 "generador", "macros", "bases", "puente"})
            QVERIFY2(hay.contains(QLatin1String(cual)),
                     qPrintable(QStringLiteral("falta el modulo %1")
                                    .arg(QLatin1String(cual))));
    }

    // ── el informe ──────────────────────────────────────────────────────

    // **Se abre sin internet.** Un informe que pide una tipografía de fuera es
    // un informe que en un equipo sin salida sale desnudo, y este proyecto tiene
    // una regla entera sobre eso.
    void elInformeNoPideNadaDeFuera() {
        Vuelta v;
        v.cuando = QStringLiteral("2026-01-01-000000");
        v.equipo = QStringLiteral("equipo");
        v.version = QStringLiteral("1.0");
        Medicion m;
        m.modulo = QStringLiteral("busqueda");
        m.que = QStringLiteral("buscar una letra");
        m.mediana = 26;
        m.peor = 28;
        m.muestras = 9;
        m.limite = 30;
        v.mediciones = {m};

        const QString html = ReporteDelBanco::comoHtml(v, Vuelta{}, QString());

        for (const char* que : {"http://", "https://", "//cdn", "<link"})
            QVERIFY2(!html.contains(QLatin1String(que), Qt::CaseInsensitive),
                     qPrintable(QStringLiteral("el informe pide %1")
                                    .arg(QLatin1String(que))));

        // Y lo que rozaba su limite esta arriba y marcado.
        QVERIFY2(html.contains(QStringLiteral("Rozando su l")),
                 "no salio la seccion de lo que roza su limite");
        QVERIFY2(html.contains(QStringLiteral("buscar una letra")),
                 "no salio la medicion");
    }

    // Guardar dos vueltas y que la segunda se compare con la primera.
    void laSegundaVueltaSeComparaConLaPrimera() {
        Vuelta una;
        una.cuando = QStringLiteral("2026-01-01-000000");
        Medicion m;
        m.modulo = QStringLiteral("x");
        m.que = QStringLiteral("y");
        m.mediana = 10;
        m.muestras = 5;
        una.mediciones = {m};
        QVERIFY(!ReporteDelBanco::guardar(una).isEmpty());

        Vuelta otra = una;
        otra.cuando = QStringLiteral("2026-01-02-000000");
        otra.mediciones.first().mediana = 20;
        QVERIFY(!ReporteDelBanco::guardar(otra).isEmpty());

        QCOMPARE(ReporteDelBanco::vueltas().size(), 2);
        // La mas nueva primero: comparar «la ultima con la anterior» depende de
        // eso, y del reves compararia al reves.
        QCOMPARE(ReporteDelBanco::vueltas().first(),
                 QStringLiteral("2026-01-02-000000"));

        const QString dice = ReporteDelBanco::comoTexto(
            otra, ReporteDelBanco::leer(QStringLiteral("2026-01-01-000000")));
        QVERIFY2(dice.contains(QStringLiteral("+100")),
                 qPrintable(QStringLiteral("no dijo que se dobló: %1").arg(dice)));
    }

private:
    QTemporaryDir m_dir;
    QByteArray m_anterior;
};

LEMON_PRUEBA(PruebaBanco);

#include "tst_banco.moc"
