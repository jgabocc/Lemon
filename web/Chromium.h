// Dónde está el navegador, cómo se arranca, y por qué puerto se le habla.
//
// ── por qué va embutido ─────────────────────────────────────────────────────
//
// `Docs/LemonPie.md` §9 decía lo contrario: usar el Chrome o el Edge que la
// máquina ya tenga, porque empaquetar Chromium son 150 MB. La decisión está
// cambiada y la razón es que **una herramienta de automatización que depende de
// lo que el equipo tenga instalado no está completa**.
//
// Lo que se rompe si no va embutido no es un detalle: una suite que pasa en el
// equipo de quien la escribió y falla en el agente de integración porque allí
// el Edge es tres versiones más viejo. El navegador es parte del sistema bajo
// prueba, así que **qué navegador y qué versión** es parte de la evidencia
// (§6), y eso solo se puede prometer si lo pone Lemon.
//
// Se sigue buscando el del sistema si el embutido no está, porque un
// desarrollador que compila el repositorio no tiene por qué bajarse 150 MB para
// correr una prueba. Pero lo que se entrega lleva el suyo.
//
// ── y por qué eso no rompe la octava regla ──────────────────────────────────
//
// Embutir es lo contrario de descargar. No se baja nada en tiempo de ejecución
// y no se depende de que exista una red. Lo que sí hay que apagar es lo que
// Chromium hace por su cuenta —el actualizador de componentes, la telemetría,
// la navegación segura—, y de eso van la mitad de los argumentos de arranque.
// Sin apagarlos, «compruébalo con un proxy» dejaría de ser verdad y sería el
// navegador quien la rompiera, no Lemon.
//
// ── qué se puede probar aquí y qué no ───────────────────────────────────────
//
// Todo lo de este archivo es texto: una lista de sitios donde mirar, una lista
// de argumentos, y un archivo de dos líneas que Chromium deja en el perfil.
// Nada de eso necesita un navegador delante, y por eso está separado de
// `Navegador.h`, que sí lo necesita.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Where the browser is, how it gets launched, and which port it is spoken to on.
//
// `Docs/LemonPie.md` §9 used to say the opposite — use whatever Chrome or Edge
// the machine has. That decision is reversed, because **an automation tool that
// depends on what is installed is not complete**: a suite that passes on the
// author's machine and fails on the build agent because its Edge is three
// versions older. The browser is part of the system under test, so which browser
// and which version is part of the evidence — and that can only be promised if
// Lemon supplies it.
//
// Bundling is the opposite of downloading: nothing is fetched at run time. What
// does have to be turned off is what Chromium does on its own — the component
// updater, telemetry, safe browsing — and half the launch arguments are that.
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace lemon {

// De dónde salió el navegador que se está usando. **Sale en el reporte**: qué
// navegador y qué versión corrió un caso es parte de la evidencia, no un
// detalle de la instalación.
enum class DeDondeSalio {
    NoHay,
    Embutido,     // el que Lemon trae
    DichoAMano,   // el que puso quien monta la suite
    Edge,
    Chrome,
};

struct ElNavegador {
    QString ruta;
    DeDondeSalio deDonde = DeDondeSalio::NoHay;

    bool vale() const { return deDonde != DeDondeSalio::NoHay && !ruta.isEmpty(); }
};

// Cómo se llama, para el reporte y para el mensaje de «no hay ninguno».
QString nombreDeDondeSalio(DeDondeSalio cual);

// Los sitios donde se mira, **en orden**. El embutido primero: si Lemon trae
// uno, es el que se usa, y así una suite corre igual aquí que en el agente.
QStringList dondeSeBusca(const QString& juntoAlPrograma);

// El primero que exista. `dichoAMano` gana sobre todo lo demás: quien monta la
// suite puede tener una razón —una versión concreta que reproduce un fallo— y
// no se le discute.
ElNavegador buscarElNavegador(const QString& juntoAlPrograma,
                              const QString& dichoAMano = QString());

// Lo que se le pasa al arrancarlo.
//
// Son muchos y ninguno sobra: la mitad son el perfil limpio y el puerto, y la
// otra mitad es apagar lo que Chromium hace por su cuenta contra internet.
QStringList argumentosDeArranque(const QString& carpetaDelPerfil, bool conVentana);

// El puerto y la ruta del navegador, del archivo `DevToolsActivePort` que
// Chromium deja en el perfil al arrancar.
//
// Se lee de ahí y no se fija de antemano **a propósito**: un puerto escrito a
// mano choca con otro Lemon corriendo al lado, o con cualquier cosa que ya lo
// tuviera. Pidiéndole el cero, lo elige el sistema y lo escribe aquí.
bool leerElPuertoDeDepuracion(const QByteArray& contenido, int* puerto, QString* ruta);

}  // namespace lemon
