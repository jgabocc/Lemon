#include "lemon/plataforma/AtajoGlobal.h"

#include <QObject>

namespace lemon {

QString AtajoGlobal::explicar(Resultado r, const QString& atajo) {
    switch (r) {
        case Resultado::Registrado:
            return QObject::tr("Lemon se abre con %1.").arg(atajo);
        case Resultado::YaTomado:
            return QObject::tr("Otra aplicación ya usa %1. Elige otra combinación.").arg(atajo);
        case Resultado::Invalido:
            return QObject::tr("%1 no sirve como combinación. Necesita una tecla "
                               "junto a Ctrl, Alt, Shift o la tecla de Windows.").arg(atajo);
        case Resultado::NoDisponible:
            return QObject::tr("Este equipo no permite atajos que funcionen fuera de Lemon.");
    }
    return QString();
}

AtajoGlobal::Resultado AtajoGlobalFalso::registrar(const QString& atajo) {
    liberar();
    if (atajo.trimmed().isEmpty()) return Resultado::Invalido;
    if (!m_tomado.isEmpty() && atajo == m_tomado) return Resultado::YaTomado;
    m_actual = atajo;
    return Resultado::Registrado;
}

void AtajoGlobalFalso::liberar() { m_actual.clear(); }

#ifndef Q_OS_WIN
// Fuera de Windows no hay atajos globales: se usa la versión de mentira, que
// deja el resto de Lemon funcionando y verificable.
std::unique_ptr<AtajoGlobal> crearAtajoGlobal(QObject* padre) {
    return std::make_unique<AtajoGlobalFalso>(padre);
}
#endif

}  // namespace lemon
