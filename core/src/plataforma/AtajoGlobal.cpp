#include "lemon/plataforma/AtajoGlobal.h"

#include <QObject>
#include "lemon/Textos.h"

namespace lemon {

QString AtajoGlobal::explicar(Resultado r, const QString& atajo) {
    switch (r) {
        case Resultado::Registrado:
            return F(Txt::atajo_puesto).con(QStringLiteral("atajo"), atajo);
        case Resultado::YaTomado:
            return F(Txt::atajo_ocupado).con(QStringLiteral("atajo"), atajo);
        case Resultado::Invalido:
            return F(Txt::atajo_invalido).con(QStringLiteral("atajo"), atajo);
        case Resultado::NoDisponible:
            return T(Txt::atajo_noSePuede);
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
