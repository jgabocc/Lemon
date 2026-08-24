// Las macros de ejemplo. Son la primera impresión del lenguaje.
//
// La pregunta de siempre: *¿esta prueba fallaría si la cosa no funcionara?*
//
// «Los cinco archivos están» es el envoltorio: está verde con cinco archivos
// vacíos. Lo que se comprueba aquí es que **cada uno compila**, que **cada verbo
// que llama existe de verdad**, y que **cada permiso que declara se reconoce**.
// Un ejemplo que no corre es peor que no traer ejemplos: enseña que el producto
// no se prueba a sí mismo.
//
// Y se leen **los archivos que se reparten**, no una copia escrita aquí.
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QtTest>

#include "Interprete.h"
#include "Permisos.h"
#include "Verbos.h"
#include "prueba.h"

using namespace lemon;

namespace {

QStringList idsDe(const QString& carpeta) {
    QStringList fuera;
    for (const QFileInfo& f : QDir(carpeta).entryInfoList(
             {QStringLiteral("*.lua")}, QDir::Files, QDir::Name))
        fuera.append(f.completeBaseName());
    return fuera;
}

QString leer(const QString& ruta) {
    QFile f(ruta);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(f.readAll());
}

}  // namespace

class PruebaEjemplos : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        m_raiz = QDir(QString::fromUtf8(LEMON_FUENTES))
                     .filePath(QStringLiteral("ejemplos/macros"));
        QVERIFY2(QDir(m_raiz).exists(), qPrintable(m_raiz));
    }

    // Cuatro o cinco, dice el encargo. Y **los mismos en los dos idiomas**: uno
    // que falte en un catálogo es un ejemplo que desaparece según quién mire.
    void sonLosMismosEnLosDosIdiomas() {
        const QStringList es = idsDe(QDir(m_raiz).filePath(QStringLiteral("es")));
        const QStringList en = idsDe(QDir(m_raiz).filePath(QStringLiteral("en")));

        QVERIFY2(es.size() >= 4 && es.size() <= 5,
                 qPrintable(QStringLiteral("hay %1").arg(es.size())));
        QCOMPARE(es, en);
    }

    // **Cada uno compila.** Lo dice el intérprete de verdad, no una mirada.
    void todosCompilan() {
        Interprete i;
        QVERIFY(i.vale());

        for (const QString& idioma : {QStringLiteral("es"), QStringLiteral("en")}) {
            const QString donde = QDir(m_raiz).filePath(idioma);
            for (const QString& id : idsDe(donde)) {
                const QString fuente =
                    leer(QDir(donde).filePath(id + QStringLiteral(".lua")));
                QVERIFY2(!fuente.isEmpty(), qPrintable(id));

                const Interprete::Resultado r = i.revisar(fuente);
                QVERIFY2(r.bien,
                         qPrintable(QStringLiteral("%1/%2: linea %3: %4")
                                        .arg(idioma, id)
                                        .arg(r.linea)
                                        .arg(r.porque)));
            }
        }
    }

    // Cada `lemon.algo` que llaman **existe**. Un verbo inventado compila igual
    // y revienta al ejecutarse, que es justo delante de quien acaba de instalar.
    void cadaVerboQueLlamanExiste() {
        static const QRegularExpression llamada(
            QStringLiteral("lemon\\.([A-Za-z_][A-Za-z0-9_]*)"));

        int cuantas = 0;
        for (const QString& idioma : {QStringLiteral("es"), QStringLiteral("en")}) {
            const QString donde = QDir(m_raiz).filePath(idioma);
            for (const QString& id : idsDe(donde)) {
                const QString fuente =
                    leer(QDir(donde).filePath(id + QStringLiteral(".lua")));
                auto it = llamada.globalMatch(fuente);
                while (it.hasNext()) {
                    const QString verbo = it.next().captured(1);
                    ++cuantas;
                    QVERIFY2(buscarVerbo(verbo) != nullptr,
                             qPrintable(QStringLiteral("%1/%2 llama a lemon.%3, "
                                                       "que no existe")
                                            .arg(idioma, id, verbo)));
                }
            }
        }
        // El canario: si la expresión no encontrara nada, lo de arriba pasaría
        // sin comprobar ni un verbo.
        QVERIFY2(cuantas >= 20, qPrintable(QStringLiteral("solo %1").arg(cuantas)));
    }

    // Los permisos que declaran se reconocen, y **ninguno pide `run`**.
    void losPermisosSeReconocenYNingunoPideEjecutar() {
        for (const QString& idioma : {QStringLiteral("es"), QStringLiteral("en")}) {
            const QString donde = QDir(m_raiz).filePath(idioma);
            for (const QString& id : idsDe(donde)) {
                const QString fuente =
                    leer(QDir(donde).filePath(id + QStringLiteral(".lua")));
                const LoQuePide pide = loQuePideLaMacro(fuente);

                QVERIFY2(pide.vale(),
                         qPrintable(QStringLiteral("%1/%2 declara %3, que no se "
                                                   "reconoce")
                                        .arg(idioma, id,
                                             pide.noSeReconocen.join(
                                                 QStringLiteral(", ")))));
                QVERIFY2(!pide.permisos.contains(Permiso::Ejecutar),
                         qPrintable(QStringLiteral("%1/%2 pide run").arg(idioma, id)));
                QVERIFY2(!pide.permisos.contains(Permiso::Red),
                         qPrintable(QStringLiteral("%1/%2 pide net").arg(idioma, id)));
            }
        }
    }

    // Están comentados. Un ejemplo sin explicar no enseña nada: se lee para
    // entenderlo, no para admirarlo.
    void todosVienenExplicados() {
        for (const QString& idioma : {QStringLiteral("es"), QStringLiteral("en")}) {
            const QString donde = QDir(m_raiz).filePath(idioma);
            for (const QString& id : idsDe(donde)) {
                const QString fuente =
                    leer(QDir(donde).filePath(id + QStringLiteral(".lua")));
                int comentarios = 0;
                for (const QString& l : fuente.split(QLatin1Char('\n')))
                    if (l.trimmed().startsWith(QStringLiteral("--"))) ++comentarios;
                QVERIFY2(comentarios >= 5,
                         qPrintable(QStringLiteral("%1/%2 tiene %3 lineas de "
                                                   "comentario")
                                        .arg(idioma, id)
                                        .arg(comentarios)));
            }
        }
    }

    // Y **están traducidos de verdad**: el nombre que se enseña -la primera
    // linea- no puede ser el mismo en los dos catalogos.
    //
    // Sin esto, copiar la carpeta `es` a `en` dejaria todo lo de arriba verde y
    // la mitad de la gente leyendo un idioma que no es el suyo. Es el mismo
    // fallo que tuvo la wiki con cuatro paginas.
    void estanTraducidosDeVerdad() {
        const QString es = QDir(m_raiz).filePath(QStringLiteral("es"));
        const QString en = QDir(m_raiz).filePath(QStringLiteral("en"));

        for (const QString& id : idsDe(es)) {
            const QString unaEs =
                leer(QDir(es).filePath(id + QStringLiteral(".lua")))
                    .section(QLatin1Char('\n'), 0, 0);
            const QString unaEn =
                leer(QDir(en).filePath(id + QStringLiteral(".lua")))
                    .section(QLatin1Char('\n'), 0, 0);
            QVERIFY2(!unaEs.isEmpty() && unaEs != unaEn,
                     qPrintable(QStringLiteral("%1 dice lo mismo en los dos: %2")
                                    .arg(id, unaEs)));
        }
    }

private:
    QString m_raiz;
};

LEMON_PRUEBA(PruebaEjemplos);

#include "tst_ejemplos.moc"
