// Lo que se ve la primera vez, mientras Lemon hace la lista del equipo.
//
// ── por qué existe ──────────────────────────────────────────────────────────
//
// La primera vez hay que recorrer los discos enteros, y eso son minutos. Sin
// nada delante, Lemon parece roto: una barra donde se escribe, y nada que
// aparece. Quien lo abre por primera vez no sabe que hay un trabajo detrás, y lo
// que no se explica se interpreta —normalmente para mal—.
//
// ── y por qué no deja buscar ────────────────────────────────────────────────
//
// Porque buscar sobre media lista **contesta mal**. No «menos», mal: lo que no
// se ha leído todavía no está, y una respuesta incompleta que no se anuncia como
// incompleta es peor que ninguna. La segunda vez esto no aparece —el índice ya
// está— y se busca desde el primer instante.
//
// Esto no es una interrupción de las que prohíbe la regla 4: no salta encima de
// nada ni pide nada. Es el estado en el que Lemon está, dicho donde se mira.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What shows the first time, while Lemon builds the list of the computer.
//
// The first run has to walk whole disks, and that takes minutes. With nothing in
// front, Lemon looks broken: a bar to type in and nothing coming back. Whoever
// opens it for the first time has no idea there is work behind, and what is not
// explained gets interpreted — usually badly.
//
// And it does not let you search because searching half a list **answers
// wrongly**. Not "less", wrongly: what has not been read yet is not there, and an
// incomplete answer that does not announce itself as incomplete is worse than no
// answer. The second time this never appears — the index is already there — and
// search works from the first instant.
//
// This is not one of the interruptions rule 4 forbids: it jumps on top of
// nothing and asks for nothing. It is the state Lemon is in, said where you look.
#pragma once

#include <QWidget>

#include "lemon/Escaner.h"
#include "lemon/Theme.h"

namespace lemon {

class Preparando : public QWidget {
    Q_OBJECT

public:
    explicit Preparando(QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);
    // Lo último que dijo el escaneo. De aquí salen la cuenta y la fase.
    void establecerProgreso(const ProgresoEscaneo& estado);

    // Todo lo que dice, junto y en texto liso, para la herramienta de pruebas.
    QString todoLoQueDice() const;

protected:
    void paintEvent(QPaintEvent* e) override;
    void timerEvent(QTimerEvent* e) override;
    void showEvent(QShowEvent* e) override;
    void hideEvent(QHideEvent* e) override;

private:
    // La barra no sabe cuánto falta mientras se lee el disco —nadie sabe cuántos
    // archivos hay hasta haberlos contado—, así que ahí se mueve sola. En la
    // fase de detalles sí hay total, y entonces marca lo que lleva.
    bool hayCuantoFalta() const;
    double loQueLleva() const;

    Tema m_tema;
    ProgresoEscaneo m_estado;
    int m_reloj = 0;
    int m_paso = 0;
};

}  // namespace lemon
