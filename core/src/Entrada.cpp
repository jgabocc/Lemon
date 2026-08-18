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
    return limpio.normalized(QString::NormalizationForm_C).toCaseFolded();
}

}  // namespace lemon
