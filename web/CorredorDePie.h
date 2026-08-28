// Quien corre un caso de Lemon Pie de principio a fin.
//
// ── por qué esto no ejecuta Lua ─────────────────────────────────────────────
//
// El intérprete corre en `lemon-macro`, su propio proceso, como cualquier otra
// macro. Aquí se atiende lo que pide. Es **la regla de `LemonPie.md` §2**: la
// macro pide, Lemon hace, y ningún verbo de navegador se ejecuta dentro del
// proceso donde está el Lua.
//
// Meter el intérprete aquí habría sido bastante más corto, y habría convertido
// el encierro en un adorno: un Lua que comparte proceso con el navegador tiene
// manos aunque no las use.
//
// ── lo que sí hace ──────────────────────────────────────────────────────────
//
// Lee la macro, mira qué sitios declaró, abre el navegador con esa lista, lanza
// el proceso de la macro y contesta a cada cosa que pide — llevando la cuenta
// del caso, de los pasos y de la evidencia. Al final tiene una ejecución
// entera, lista para el informe.
//
// ── y por qué el código de salida importa ───────────────────────────────────
//
// Esto se llama desde un planificador de tareas o desde un agente de
// integración continua (§2, §11 P.8), y lo único que esos leen es el código de
// salida. Cero si todos los casos pasaron, uno si alguno falló, y **dos si ni
// siquiera se pudo correr** — que es distinto y quien lo recibe tiene que poder
// distinguirlo.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Who runs a Lemon Pie case from start to finish.
//
// The interpreter runs in `lemon-macro`, its own process, like any other macro.
// This is where what it asks for gets served. Putting the interpreter in here
// would have been much shorter and would have turned the sandbox into
// decoration: a Lua sharing a process with the browser has hands even if it
// never uses them.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include "Navegador.h"
#include "Pagina.h"
#include "lemon/CasoDePrueba.h"
#include "lemon/Evidencia.h"
#include "lemon/Informe.h"
#include "lemon/Selectores.h"

namespace lemon {

class CorredorDePie {
public:
    struct ComoCorrer {
        QString proyecto;
        QString entorno;
        QString piePagina;
        QString colorPrincipal;
        QString logoPng;
        // Ventana visible de fábrica. En un agente de integración no hay
        // escritorio, así que ahí se apaga a propósito y no por descuido.
        bool conVentana = true;
        int esperaMs = 10000;
        // Lo que no puede salir en la evidencia. Lo pone quien lanza, porque es
        // quien sabe qué credenciales resolvió.
        QStringList loQueNoPuedeSalir;
        int topeDeFilas = 200;
        bool adjuntarLasConsultasSolas = false;
    };

    CorredorDePie();
    ~CorredorDePie();

    CorredorDePie(const CorredorDePie&) = delete;
    CorredorDePie& operator=(const CorredorDePie&) = delete;

    void establecerComoCorrer(const ComoCorrer& como);

    // Corre un archivo. Devuelve false solo si **no se pudo correr**; que el
    // caso falle no es un fallo de esto.
    bool correr(const QString& ruta, QString* porque);

    const LaEjecucion& ejecucion() const { return m_ejecucion; }

    // Cero si todo pasó, uno si algo falló, dos si no se pudo correr.
    int codigoDeSalida() const;

private:
    bool atender(const QString& verbo, const QJsonObject& args, QJsonValue* valor,
                 QString* porque);
    Selector selectorDe(const QJsonObject& args, int cual, int opciones) const;

    LaEjecucion m_ejecucion;
    ComoCorrer m_como;
    CasoDePrueba m_caso;
    Evidencias m_evidencias;
    Selectores m_selectores;
    Navegador* m_navegador = nullptr;
    Pagina* m_pagina = nullptr;
    Pestana m_pestana;
    qint64 m_pasoEmpezo = 0;
    bool m_sePudoCorrer = false;
};

}  // namespace lemon
