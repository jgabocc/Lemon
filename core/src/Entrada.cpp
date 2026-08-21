#include "lemon/Entrada.h"

namespace lemon {

QString Entrada::carpetaContenedora() const {
    const int corte = ruta.lastIndexOf(QLatin1Char('\\'));
    if (corte < 0) return ruta;
    // La raíz de una unidad conserva su barra —"C:\"— y además se contiene a
    // sí misma: por encima no hay nada.
    if (corte <= 2) return ruta.left(3);
    return ruta.left(corte);
}

// Lo que una letra vale cuando cuenta como otra.
//
// `toCaseFolded` de Qt hace el plegado *simple*: el que deja cada letra en una
// sola letra. Hay unas cuantas que en el plegado completo se abren en dos, y
// justo esas son las que rompen una búsqueda:
//
//   ß   →  ss     «Straße» y «Strasse» son la misma calle, y en Alemania se
//                escriben las dos.
//   ﬀ ﬁ ﬂ →  ff fi fl   Ligaduras que algunos programas meten al guardar
//                    un nombre, y que nadie teclea.
//
// Y una que no es de plegado sino de criterio: la «ı» turca, la i sin punto.
// Es una letra distinta de la «i», no un acento. Se pliega igual de todos
// modos, por lo mismo que la ñ se pliega a n: quien escribe deprisa «isik»
// tiene que encontrar «Işık». Un buscador que obliga a acertar con el
// teclado no sirve de nada.
QString abiertaEnDos(QChar c) {
    switch (c.unicode()) {
        case 0x00DF: return QStringLiteral("ss");    // ß
        case 0x1E9E: return QStringLiteral("ss");    // ẞ
        case 0xFB00: return QStringLiteral("ff");
        case 0xFB01: return QStringLiteral("fi");
        case 0xFB02: return QStringLiteral("fl");
        case 0xFB03: return QStringLiteral("ffi");
        case 0xFB04: return QStringLiteral("ffl");
        case 0xFB05: return QStringLiteral("st");
        case 0xFB06: return QStringLiteral("st");
        case 0x0131: return QStringLiteral("i");     // ı
        case 0x0130: return QStringLiteral("i");     // İ
        default: return {};
    }
}

QString plegar(const QString& texto) {
    // Se descompone en letra + acento y se tiran los acentos: así "garíta"
    // y "garita" se buscan igual. Después, a minúsculas.
    const QString descompuesto = texto.normalized(QString::NormalizationForm_D);

    QString limpio;
    limpio.reserve(descompuesto.size());
    for (const QChar c : descompuesto) {
        // Las marcas diacríticas quedan fuera.
        if (c.category() == QChar::Mark_NonSpacing
            || c.category() == QChar::Mark_SpacingCombining
            || c.category() == QChar::Mark_Enclosing)
            continue;
        limpio.append(c);
    }

    // Esto también convierte la ñ en n, porque Unicode la descompone en n más
    // tilde. Se deja así a propósito: quien escribe "manana" con prisa
    // encuentra "mañana", que es lo que se espera de un buscador.
    //
    // El plegado de mayúsculas es el de Unicode y no el del país que esté
    // puesto. Con la regla turca, «I» baja a «ı» en vez de a «i», y entonces
    // buscar «Istanbul» en un equipo turco no encuentra «istanbul» mientras que
    // en el de al lado sí. Lo mismo tiene que salir en todas partes.
    const QString plegado =
        limpio.normalized(QString::NormalizationForm_C).toCaseFolded();

    // Y las que se abren en dos. Se mira antes si hay alguna: recorrer letra a
    // letra cuesta, y en la inmensa mayoría de los nombres no hay ninguna.
    bool hayAlguna = false;
    for (const QChar c : plegado)
        if (!abiertaEnDos(c).isEmpty()) {
            hayAlguna = true;
            break;
        }
    if (!hayAlguna) return plegado;

    QString abierto;
    abierto.reserve(plegado.size() + 4);
    for (const QChar c : plegado) {
        const QString dos = abiertaEnDos(c);
        if (dos.isEmpty())
            abierto.append(c);
        else
            abierto.append(dos);
    }
    return abierto;
}

}  // namespace lemon
