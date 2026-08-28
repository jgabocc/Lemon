#include "Paginas.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTextStream>

#include "Markdown.h"
#include "Plantilla.h"
#include "lemon/Ordenes.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// De dónde sale cada página, en cada idioma.
//
// Un documento que solo existe en español —`PROGRESS.md`, `VERIFY-WINDOWS.md`,
// `MACROS.md`— se presenta igual en las dos: es mejor tenerlo en un idioma que
// no tenerlo. Que está en español lo dice la propia página.
struct DeDonde {
    const char* id;
    const char* archivo;     // vacío: se genera desde el código
    const char* archivoEs;   // el de la versión española, si es otro
    const char* tituloEn;
    const char* tituloEs;
};

const DeDonde kPaginas[] = {
    // La ayuda va **la primera**: es lo que abre quien no sabe todavía nada, y
    // lo demás de esta wiki habla de cómo está hecho Lemon, no de cómo se usa.
    {"help", "AYUDA.en.md", "AYUDA.md", "Help", "Ayuda"},
    {"what-is", "Lemon.en.md", "Lemon.md", "What Lemon is", "Qué es Lemon"},
    {"how-it-works", "ESTADO.en.md", "ESTADO.md", "How it works", "Cómo funciona"},
    {"code", "", "", "Code reference", "Referencia del código"},
    {"cli", "", "", "The command line", "La línea de órdenes"},
    {"macros", "MACROS.en.md", "MACROS.md", "Macros", "Macros"},
    // Lemon Pie va **detrás de las macros y no dentro**: se escribe con el mismo
    // intérprete, pero quien lo abre viene a automatizar una web y a llevarse un
    // informe, no a aprender qué es una macro. Meterlo dentro de la de macros lo
    // dejaría en el sótano de un documento que ya es largo.
    {"pie", "PIE.en.md", "PIE.md", "Lemon Pie", "Lemon Pie"},
    {"history", "PROGRESS.en.md", "PROGRESS.md", "History", "Historia"},
    {"by-hand", "VERIFY-WINDOWS.en.md", "VERIFY-WINDOWS.md", "Checks by hand",
     "Comprobaciones a mano"},
};

QString leerArchivo(const QString& ruta) {
    QFile f(ruta);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);
    return in.readAll();
}

bool escribirArchivo(const QString& ruta, const QString& que) {
    QDir().mkpath(QFileInfo(ruta).absolutePath());
    QFile f(ruta);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out << que;
    return true;
}

bool enIngles(const QString& idioma) { return idioma == QLatin1String("en"); }

}  // namespace

// ── la consola, desde el propio catálogo ────────────────────────────────────

QString Paginas::consolaEnMarkdown(const QString& idioma) {
    const bool ing = enIngles(idioma);
    Textos::establecerIdioma(idioma);

    QString md;
    md += ing ? QStringLiteral("# The command line\n\n")
              : QStringLiteral("# La línea de órdenes\n\n");
    md += ing
              ? QStringLiteral(
                    "This page is **generated from the command catalogue itself**, not "
                    "written by hand. A new command shows up here without anyone "
                    "touching this page, and it cannot go stale.\n\n"
                    "The console is a contract: command names, flag names and `--json` "
                    "keys are English and never change. The long-standing Spanish names "
                    "are permanent aliases.\n\n")
              : QStringLiteral(
                    "Esta página se **genera del propio catálogo de órdenes**, no está "
                    "escrita a mano. Una orden nueva aparece aquí sin que nadie toque "
                    "esta página, y no puede quedarse vieja.\n\n"
                    "La consola es contrato: los nombres de las órdenes, los de las "
                    "banderas y las claves de `--json` van en inglés y no cambian. Los "
                    "nombres de siempre en español son alias permanentes.\n\n");

    // Los códigos de salida: un script tiene que poder distinguir por qué falló.
    md += ing ? QStringLiteral("## Exit codes\n\n") : QStringLiteral("## Códigos de salida\n\n");
    md += ing ? QStringLiteral("| code | meaning |\n|---|---|\n")
              : QStringLiteral("| código | qué pasó |\n|---|---|\n");
    for (const QJsonValue& v : codigosDeSalida()) {
        const QJsonObject o = v.toObject();
        md += QStringLiteral("| `%1` | %2 |\n")
                  .arg(o.value(QStringLiteral("code")).toInt())
                  .arg(o.value(QStringLiteral("meaning")).toString());
    }
    md += QLatin1Char('\n');

    for (const QJsonValue& v : catalogoEnJson()) {
        const QJsonObject o = v.toObject();
        md += QStringLiteral("## %1\n\n").arg(o.value(QStringLiteral("name")).toString());
        md += o.value(QStringLiteral("what")).toString() + QStringLiteral("\n\n");
        md += QStringLiteral("```\n%1\n```\n\n")
                  .arg(o.value(QStringLiteral("usage")).toString());

        const QJsonArray alias = o.value(QStringLiteral("aliases")).toArray();
        if (!alias.isEmpty()) {
            QStringList cuales;
            for (const QJsonValue& a : alias)
                cuales.append(QStringLiteral("`%1`").arg(a.toString()));
            md += (ing ? QStringLiteral("Also answers to %1.\n\n")
                       : QStringLiteral("Responde también a %1.\n\n"))
                      .arg(cuales.join(QStringLiteral(", ")));
        }

        const QJsonArray banderas = o.value(QStringLiteral("flags")).toArray();
        if (!banderas.isEmpty()) {
            md += ing ? QStringLiteral("| flag | | what it does |\n|---|---|---|\n")
                      : QStringLiteral("| bandera | | qué hace |\n|---|---|---|\n");
            for (const QJsonValue& b : banderas) {
                const QJsonObject f = b.toObject();
                QString nombre =
                    QStringLiteral("`--%1`").arg(f.value(QStringLiteral("name")).toString());
                if (f.value(QStringLiteral("takesValue")).toBool())
                    nombre += QStringLiteral(" `<%1>`")
                                  .arg(f.value(QStringLiteral("value")).toString());

                QStringList suyos;
                for (const QJsonValue& a : f.value(QStringLiteral("aliases")).toArray())
                    suyos.append(QStringLiteral("`--%1`").arg(a.toString()));

                md += QStringLiteral("| %1 | %2 | %3 |\n")
                          .arg(nombre, suyos.join(QStringLiteral(", ")),
                               f.value(QStringLiteral("what")).toString());
            }
            md += QLatin1Char('\n');
        }

        const QJsonArray ejemplos = o.value(QStringLiteral("examples")).toArray();
        if (!ejemplos.isEmpty()) {
            md += QStringLiteral("```\n");
            for (const QJsonValue& e : ejemplos)
                md += e.toString() + QLatin1Char('\n');
            md += QStringLiteral("```\n\n");
        }
    }
    return md;
}

// ── la referencia del código, desde las cabeceras ───────────────────────────

QString Paginas::referenciaDelCodigo(const QString& raiz, const QString& idioma,
                                     QString* porque) {
    const bool ing = enIngles(idioma);
    QString md;
    md += ing ? QStringLiteral("# Code reference\n\n")
              : QStringLiteral("# Referencia del código\n\n");
    md += ing
              ? QStringLiteral(
                    "**Generated from the headers of `lemon-core`, not written by "
                    "hand.** A reference written by hand starts lying in three "
                    "weeks.\n\nWhat is listed is the public surface: the classes and "
                    "the methods another part of Lemon can call. The comment above "
                    "each header says what the piece is for and why it is the way it "
                    "is; that is where the reasoning lives.\n\n")
              : QStringLiteral(
                    "**Generada de las cabeceras de `lemon-core`, no escrita a mano.** "
                    "Una referencia escrita a mano miente a las tres semanas.\n\nLo "
                    "que sale es la superficie pública: las clases y los métodos que "
                    "otra parte de Lemon puede llamar. El comentario de arriba de cada "
                    "cabecera dice para qué es la pieza y por qué es así; ahí es donde "
                    "está el porqué.\n\n");

    const QDir carpeta(QDir(raiz).filePath(QStringLiteral("core/include/lemon")));
    if (!carpeta.exists()) {
        if (porque)
            *porque = QStringLiteral("no está %1").arg(carpeta.absolutePath());
        return md;
    }

    static const QRegularExpression deClase(
        QStringLiteral("^\\s*(?:class|struct)\\s+([A-Za-z_][A-Za-z0-9_]*)\\s*[{:]"));
    // Un método público: algo que devuelve algo y lleva paréntesis.
    static const QRegularExpression deMetodo(
        QStringLiteral("^\\s{4}([A-Za-z_~][^;{]*\\([^;]*\\)[^;{]*)[;{]"));

    for (const QFileInfo& f :
         carpeta.entryInfoList({QStringLiteral("*.h")}, QDir::Files, QDir::Name)) {
        const QString texto = leerArchivo(f.absoluteFilePath());
        if (texto.isEmpty()) continue;

        md += QStringLiteral("## %1\n\n").arg(f.fileName());

        // El comentario de cabecera: es lo que de verdad explica la pieza, y
        // viene en los dos idiomas.
        //
        // El código se comenta en español, que es la lengua en la que se trabaja
        // aquí. Pero esto sale publicado, y la wiki va en los dos idiomas: por eso
        // cada cabecera lleva su versión en inglés detrás del marcador. Si falta,
        // no se construye —igual que si faltara una página—: media wiki en cada
        // idioma es peor que ninguna, y no se ve hasta que alguien la abre.
        QString enEspanol, enIngl;
        bool yaEnIngles = false;
        for (const QString& l : texto.split(QLatin1Char('\n'))) {
            if (!l.startsWith(QStringLiteral("//"))) break;
            const QString limpia = l.mid(2).trimmed();
            if (limpia.startsWith(QString::fromUtf8("\u2500\u2500 EN"))) {
                yaEnIngles = true;
                continue;
            }
            (yaEnIngles ? enIngl : enEspanol) += limpia + QLatin1Char('\n');
        }

        if (enEspanol.trimmed().isEmpty()) {
            if (porque)
                *porque = QStringLiteral("%1 no dice para qué es")
                              .arg(f.fileName());
            return md;
        }
        if (enIngl.trimmed().isEmpty()) {
            if (porque)
                *porque = QStringLiteral(
                              "%1 no tiene su cabecera en inglés: hace falta una "
                              "línea «// \u2500\u2500 EN \u2500\u2500» y debajo lo mismo en inglés")
                              .arg(f.fileName());
            return md;
        }
        md += (ing ? enIngl : enEspanol).trimmed() + QStringLiteral("\n\n");

        QStringList firmas;
        bool publico = false;
        for (const QString& l : texto.split(QLatin1Char('\n'))) {
            const QString t = l.trimmed();
            if (t.startsWith(QStringLiteral("public:"))) publico = true;
            else if (t.startsWith(QStringLiteral("private:"))
                     || t.startsWith(QStringLiteral("protected:")))
                publico = false;

            const QRegularExpressionMatch mc = deClase.match(l);
            if (mc.hasMatch()) {
                firmas.append(QStringLiteral("**%1**").arg(mc.captured(1)));
                publico = l.contains(QStringLiteral("struct"));
                continue;
            }
            if (!publico) continue;
            const QRegularExpressionMatch mm = deMetodo.match(l);
            if (mm.hasMatch())
                firmas.append(QStringLiteral("`%1`").arg(mm.captured(1).simplified()));
        }

        if (firmas.isEmpty()) continue;
        for (const QString& s : firmas) md += QStringLiteral("- %1\n").arg(s);
        md += QLatin1Char('\n');
    }
    return md;
}

// ── construir ───────────────────────────────────────────────────────────────

int Paginas::construir(const QString& raiz, const QString& destino, QString* porque) {
    const QStringList idiomas = {QStringLiteral("en"), QStringLiteral("es")};

    QList<Pagina> todas;
    for (const QString& idioma : idiomas) {
        for (const DeDonde& d : kPaginas) {
            Pagina p;
            p.id = QString::fromLatin1(d.id);
            p.idioma = idioma;
            p.titulo = enIngles(idioma) ? QString::fromUtf8(d.tituloEn)
                                        : QString::fromUtf8(d.tituloEs);

            QString md;
            if (p.id == QLatin1String("cli")) {
                md = consolaEnMarkdown(idioma);
            } else if (p.id == QLatin1String("code")) {
                QString falla;
                md = referenciaDelCodigo(raiz, idioma, &falla);
                if (!falla.isEmpty()) {
                    if (porque) *porque = falla;
                    return -1;
                }
            } else {
                const QString archivo = enIngles(idioma)
                                            ? QString::fromLatin1(d.archivo)
                                            : QString::fromLatin1(d.archivoEs);
                md = leerArchivo(QDir(raiz).filePath(archivo));
                if (md.isEmpty()) {
                    // Las dos lenguas tienen las mismas páginas. Si falta una,
                    // no se construye: media wiki en cada idioma es peor que
                    // ninguna, y no se ve hasta que alguien la abre.
                    if (porque)
                        *porque = QStringLiteral(
                                      "falta %1, que es la página «%2» en «%3»")
                                      .arg(archivo, p.id, idioma);
                    return -1;
                }
            }

            p.html = Markdown::aHtml(md, &p.secciones);
            p.texto = Markdown::aTextoLiso(md);
            for (const Seccion& s : p.secciones) p.anclas.append(s.ancla);
            p.paraElUsuario = p.id == QLatin1String("help");
            todas.append(p);
        }
    }

    // ── escribir ────────────────────────────────────────────────────────
    QDir().mkpath(destino);

    // ── las capturas, junto a las páginas ───────────────────────
    //
    // Las hace el arnés de casos, no una mano: una captura hecha a mano se pudre
    // en dos semanas —la interfaz cambia, la imagen no— y la ayuda pasa a enseñar
    // un Lemon que ya no existe.
    //
    // Se copian a las dos lenguas porque las páginas las piden por una ruta
    // relativa: una sola copia obligaría a subir un nivel, y una página en
    // `file://` que sube niveles es la que deja de verse al moverla de sitio.
    const QDir deLasCapturas(QDir(raiz).filePath(QStringLiteral("wiki/capturas")));
    if (deLasCapturas.exists()) {
        for (const QString& idioma : idiomas) {
            const QString aDonde = QDir(destino).filePath(
                QStringLiteral("%1/capturas").arg(idioma));
            QDir().mkpath(aDonde);
            for (const QString& una :
                 deLasCapturas.entryList(QDir::Files | QDir::NoDotAndDotDot)) {
                const QString ahi = QDir(aDonde).filePath(una);
                QFile::remove(ahi);
                QFile::copy(deLasCapturas.filePath(una), ahi);
            }
        }
    }

    int cuantas = 0;

    QJsonArray indice;
    for (const Pagina& p : todas) {
        const QString ruta =
            QDir(destino).filePath(QStringLiteral("%1/%2.html").arg(p.idioma, p.id));
        if (!escribirArchivo(ruta, Plantilla::pagina(p, todas))) {
            if (porque) *porque = QStringLiteral("no se pudo escribir %1").arg(ruta);
            return -1;
        }
        ++cuantas;

        QJsonObject o;
        o.insert(QStringLiteral("id"), p.id);
        o.insert(QStringLiteral("lang"), p.idioma);
        o.insert(QStringLiteral("title"), p.titulo);
        // El texto del buscador, acotado: un índice de un mega tarda en cargar
        // y nadie busca en el párrafo doscientos.
        o.insert(QStringLiteral("text"), p.texto.left(60000));
        indice.append(o);

        // La ayuda se busca **por dentro**.
        //
        // El buscador de la wiki encuentra páginas, y en la ayuda solo hay una:
        // buscar «macro» daría un único resultado que se llama «Ayuda» y no
        // lleva a ninguna parte. Lo que quiere quien busca ahí es la sección, y
        // por eso cada una entra por su cuenta con su ancla.
        if (!p.paraElUsuario) continue;
        for (const Seccion& s : p.secciones) {
            if (s.nivel > 3 || s.texto.trimmed().isEmpty()) continue;
            QJsonObject t;
            t.insert(QStringLiteral("id"), p.id);
            t.insert(QStringLiteral("lang"), p.idioma);
            t.insert(QStringLiteral("title"), s.titulo);
            t.insert(QStringLiteral("anchor"), s.ancla);
            t.insert(QStringLiteral("only"), p.id);
            t.insert(QStringLiteral("text"), s.texto.left(4000));
            indice.append(t);
        }
    }

    // El índice va como **guión**, no como un JSON que haya que ir a buscar.
    //
    // Traerlo con `XMLHttpRequest` funcionaba servido por HTTP y fallaba en
    // silencio abriendo la página con doble clic: los navegadores no dejan que
    // una página en `file://` pida otro archivo, ni siquiera el de al lado. Un
    // `<script>` local sí carga en los dos sitios, y no es una petición de red.
    if (!escribirArchivo(QDir(destino).filePath(QStringLiteral("buscar.js")),
                         QStringLiteral("window.LEMON_INDICE=")
                             + QString::fromUtf8(QJsonDocument(indice).toJson(
                                   QJsonDocument::Compact))
                             + QStringLiteral(";\n"))) {
        if (porque) *porque = QStringLiteral("no se pudo escribir el índice");
        return -1;
    }

    if (!escribirArchivo(QDir(destino).filePath(QStringLiteral("wiki.css")),
                         Plantilla::estilo())
        || !escribirArchivo(QDir(destino).filePath(QStringLiteral("wiki.js")),
                            Plantilla::guion())
        || !escribirArchivo(QDir(destino).filePath(QStringLiteral("index.html")),
                            Plantilla::portada())) {
        if (porque) *porque = QStringLiteral("no se pudieron escribir los recursos");
        return -1;
    }
    return cuantas;
}

}  // namespace lemon
