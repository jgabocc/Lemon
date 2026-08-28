// Texto escrito a mano en el código, saltándose el catálogo.
//
// ── por qué hace falta ──────────────────────────────────────────────────────
//
// El catálogo obliga a que cada texto esté en los dos idiomas: si falta uno, no
// compila. Pero **no impide escribir una frase a mano y no pasar por él**, y eso
// no lo caza nadie: compila, se ve bien en español, y en inglés se lee en
// español.
//
// Aparecieron cuatro de golpe mirando las capturas de la ayuda —«Ejecutar» en el
// botón de comandos, «Fijado.» en el portapapeles, «Revisando… elementos hasta
// ahora» en el índice y «Nueva carpeta», que en un Windows en inglés creaba
// carpetas llamadas así—. Cuatro no son cuatro descuidos: son un agujero.
//
// ── cómo se caza ────────────────────────────────────────────────────────────
//
// Buscando en el código de la ventana los literales con **letras que solo
// existen en español**: acentos, eñes y los signos de abrir. Un literal técnico
// no las lleva; una frase para el usuario, casi siempre sí.
//
// No las caza todas —«Run» y «Fijado» no llevan acento— pero caza la mayoría, y
// sobre todo **caza las nuevas**: quien escriba una frase con acentos se entera
// en la misma vuelta.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Text written by hand in the code, bypassing the catalogue.
//
// The catalogue forces every string to exist in both languages: if one is
// missing, it does not build. But it does not stop anyone writing a sentence by
// hand and never going through it, and nothing catches that: it compiles, it
// reads fine in Spanish, and in English it reads in Spanish.
//
// Four turned up at once while looking at the help screenshots. Four are not
// four slips: they are a hole.
//
// This looks through the window's code for literals with letters that only exist
// in Spanish —accents, tildes and the opening marks—. A technical literal does
// not carry them; a sentence for the user almost always does. It does not catch
// them all, but it catches the new ones.
#include <QDir>
#include <QFileInfo>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QTextStream>
#include <QtTest>

#include "prueba.h"

class PruebaSueltas : public QObject {
    Q_OBJECT

private slots:
    void ningunaFraseEscritaAMano() {
        const QString raiz = QString::fromUtf8(LEMON_FUENTES);
        const QDir carpeta(QDir(raiz).filePath(QStringLiteral("app/src")));
        if (!carpeta.exists()) QSKIP("no esta app/src");

        // Un literal con letras que solo existen en español. Se admite dentro de
        // un comentario: los comentarios de Lemon están en español a propósito.
        static const QRegularExpression conAcentos(
            QStringLiteral("QStringLiteral\\(\"[^\"]*[áéíóú"
                           "ÁÉÍÓÚñÑ¿¡]"
                           "[^\"]*\"\\)"));

        // El arnés vive dentro del binario pero no es la interfaz: lo que dice
        // ««esa fila no está a la vista»» lo lee quien escribe un caso, en el
        // repositorio, donde todo lo demás está en español también. Traducirlo
        // no le sirve a nadie y llenaría el catálogo de frases que ningún
        // usuario verá nunca.
        static const QStringList elArnes{QStringLiteral("Escenario.cpp"),
                                         QStringLiteral("GuionDePruebas.cpp")};

        QStringList encontradas;
        QDirIterator it(carpeta.path(), QStringList{QStringLiteral("*.cpp")},
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString ruta = it.next();
            if (elArnes.contains(QFileInfo(ruta).fileName())) continue;
            QFile f(ruta);
            if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
            QTextStream in(&f);
            in.setEncoding(QStringConverter::Utf8);

            int n = 0;
            while (!in.atEnd()) {
                const QString linea = in.readLine();
                ++n;
                // Los comentarios van en español y no se traducen.
                const QString sinEspacios = linea.trimmed();
                if (sinEspacios.startsWith(QLatin1String("//"))
                    || sinEspacios.startsWith(QLatin1String("*")))
                    continue;

                const QRegularExpressionMatch m = conAcentos.match(linea);
                if (!m.hasMatch()) continue;
                encontradas.append(QStringLiteral("%1:%2  %3")
                                       .arg(QFileInfo(ruta).fileName())
                                       .arg(n)
                                       .arg(m.captured(0).left(70)));
            }
        }

        QVERIFY2(encontradas.isEmpty(),
                 qPrintable(QStringLiteral(
                                "hay texto escrito a mano en vez de en el "
                                "catalogo, y en ingles se leera en espanol:\n  ")
                            + encontradas.join(QStringLiteral("\n  "))));
    }
};

LEMON_PRUEBA(PruebaSueltas);

#include "tst_sueltas.moc"
