#include "lemon/CasoDePrueba.h"

#include "lemon/Textos.h"

namespace lemon {

QString nombreDeComoAcabo(ComoAcabo cual) {
    switch (cual) {
        case ComoAcabo::Bien: return T(Txt::caso_paso);
        case ComoAcabo::Mal: return T(Txt::caso_fallo);
        case ComoAcabo::Preparacion: return T(Txt::caso_preparacion);
        case ComoAcabo::NoSeEjecuto: return T(Txt::caso_noSeEjecuto);
    }
    return QString();
}

CasoDePrueba::CasoDePrueba() = default;

bool CasoDePrueba::declarar(const DatosDelCaso& que) {
    if (que.titulo.trimmed().isEmpty()) {
        m_queja = T(Txt::caso_sinTitulo);
        return false;
    }
    m_datos = que;
    m_datos.titulo = que.titulo.trimmed();
    m_declarado = true;
    m_queja.clear();
    return true;
}

PasoDelCaso* CasoDePrueba::abierto() {
    if (!m_hayDentro || m_pasos.isEmpty()) return nullptr;
    return &m_pasos.last();
}

bool CasoDePrueba::abrirPaso(const QString& descripcion, bool blando) {
    PasoDelCaso paso;
    paso.descripcion = descripcion.trimmed();
    paso.blando = blando;

    // Un paso duro falló antes. Este no se ejecuta **y se anota igual**: si
    // desapareciera, el reporte enseñaría siete de diez y quien lo lee creería
    // que el caso tenía siete.
    if (m_hayQueParar) {
        paso.comoAcabo = ComoAcabo::NoSeEjecuto;
        m_pasos.append(paso);
        return false;
    }

    // De entrada, preparación. Solo lo cambia lo que pase dentro: una aserción
    // o un `actual`. Empezar en «bien» sería inventar un aprobado para un paso
    // que todavía no ha mirado nada.
    paso.comoAcabo = ComoAcabo::Preparacion;
    m_pasos.append(paso);

    m_hayDentro = true;
    m_seActuo = false;
    m_hayReal = false;
    m_huboAsercion = false;
    return true;
}

void CasoDePrueba::esperar(const QString& que) {
    PasoDelCaso* paso = abierto();
    if (!paso) return;

    if (m_seActuo) {
        // No falla el paso: avisa. La diferencia importa —el caso puede seguir
        // siendo correcto— pero queda escrito, porque un esperado escrito
        // después de ver el resultado no es un esperado.
        paso->avisos.append(F(Txt::caso_esperadoTarde)
                                .con(QStringLiteral("paso"), paso->descripcion));
    }
    paso->esperado = que;
}

void CasoDePrueba::seActuo() {
    if (abierto()) m_seActuo = true;
}

void CasoDePrueba::real(const QString& que) {
    PasoDelCaso* paso = abierto();
    if (!paso) return;
    paso->reales.append(que);
    m_hayReal = true;
    if (paso->comoAcabo == ComoAcabo::Preparacion) paso->comoAcabo = ComoAcabo::Bien;
}

void CasoDePrueba::laAsercionEncontro(const QString& que) {
    PasoDelCaso* paso = abierto();
    if (!paso) return;

    const bool primera = !m_huboAsercion;
    m_huboAsercion = true;
    if (paso->comoAcabo == ComoAcabo::Preparacion) paso->comoAcabo = ComoAcabo::Bien;

    // Solo la primera, y solo si nadie lo declaró a mano. Lo explícito manda
    // siempre (§4): quien escribió `actual` sabe qué quería enseñar.
    if (!primera || m_hayReal) return;
    paso->reales.append(que);
}

void CasoDePrueba::fallo(const QString& porque) {
    PasoDelCaso* paso = abierto();
    if (!paso) return;

    paso->comoAcabo = ComoAcabo::Mal;
    if (paso->porque.isEmpty()) paso->porque = porque;
    if (!paso->blando) m_hayQueParar = true;
}

void CasoDePrueba::cerrarPaso(qint64 ms) {
    PasoDelCaso* paso = abierto();
    if (!paso) return;
    paso->ms = ms;
    m_hayDentro = false;
}

void CasoDePrueba::adjuntar(const UnaEvidencia& una) {
    PasoDelCaso* paso = abierto();
    if (!paso) return;
    paso->evidencias.append(una);
}

void CasoDePrueba::adjuntar(const QList<UnaEvidencia>& unas) {
    PasoDelCaso* paso = abierto();
    if (!paso) return;
    paso->evidencias.append(unas);
}

int CasoDePrueba::cuantos(ComoAcabo cual) const {
    int n = 0;
    for (const PasoDelCaso& p : m_pasos)
        if (p.comoAcabo == cual) ++n;
    return n;
}

bool CasoDePrueba::paso() const {
    if (!m_declarado) return false;
    for (const PasoDelCaso& p : m_pasos)
        if (p.comoAcabo == ComoAcabo::Mal) return false;
    return true;
}

qint64 CasoDePrueba::ms() const {
    qint64 total = 0;
    for (const PasoDelCaso& p : m_pasos) total += p.ms;
    return total;
}

}  // namespace lemon
