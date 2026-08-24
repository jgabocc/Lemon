#include "Preguntar.h"

#include "lemon/Textos.h"

namespace lemon {
namespace {

Preguntar::Quien& elQuePregunta() {
    static Preguntar::Quien suyo;
    return suyo;
}

Preguntar::QuienPorTexto& elQuePideTexto() {
    static Preguntar::QuienPorTexto suyo;
    return suyo;
}

}  // namespace

void Preguntar::loHaceEste(Quien quien) { elQuePregunta() = std::move(quien); }

bool Preguntar::hayQuien() { return static_cast<bool>(elQuePregunta()); }

QString Preguntar::conAcciones(const QString& texto, const QStringList& acciones,
                               const QString& segura, bool copiable) {
    if (!elQuePregunta()) return {};
    return elQuePregunta()(texto, acciones, segura, copiable);
}

void Preguntar::elTextoLoPideEste(QuienPorTexto quien) {
    elQuePideTexto() = std::move(quien);
}

bool Preguntar::porTexto(const QString& pregunta, QString* respuesta,
                         const QString& valorInicial) {
    if (!elQuePideTexto()) return false;
    return elQuePideTexto()(pregunta, respuesta, valorInicial);
}

bool Preguntar::siONo(const QString& texto, const QString& queSi,
                      const QString& queNo) {
    // **El que no hace daño es el elegido de entrada**, y por eso va segundo y
    // se pasa como el seguro. Quien pulse Enter sin leer no rompe nada.
    const QString noHacerNada = queNo.isEmpty() ? T(Txt::mensaje_cancelar) : queNo;
    const QString cual =
        conAcciones(texto, {queSi, noHacerNada}, noHacerNada, /*copiable=*/false);
    return cual == queSi;
}

}  // namespace lemon
