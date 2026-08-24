// Lo que decide la empresa, por encima de lo que decida quien usa el equipo.
//
// Sin esto, ningún departamento de TI despliega Lemon: lo primero que preguntan
// no es qué hace, es **qué pueden apagar**.
//
// La política se lee de `HKLM\SOFTWARE\Policies\Lemon`, que es donde Windows
// espera encontrarla y donde la escriben las directivas de grupo. **Gana
// siempre**: si la política dice que los comandos están apagados, no hay
// interruptor que los encienda, y el interruptor se ve —deshabilitado, con una
// frase llana— en vez de desaparecer. Una opción que desaparece parece un fallo;
// una que está y no se puede tocar dice quién manda.
//
// `HKLM` y no `HKCU` a propósito: `HKCU` lo escribe el propio usuario, así que
// una política ahí no sería una política. Lo que hay en `HKCU\...\Policies` se
// lee **solo cuando se pide expresamente**, y eso lo pide una prueba, no Lemon.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What the company decides, above whatever the person using the machine
// decides.
//
// Without this no IT department deploys Lemon: the first thing they ask is not
// what it does, it is **what they can turn off**.
//
// Policy is read from `HKLM\SOFTWARE\Policies\Lemon`, which is where Windows
// expects it and where group policy writes it. It **always wins**, and what it
// fixes is shown disabled with a plain sentence rather than hidden. An option
// that disappears looks like a bug; one that is there and cannot be touched says
// who is in charge.
#pragma once

#include <QHash>
#include <QString>
#include <QVariant>

namespace lemon {

class Politica {
public:
    // Lee lo que haya. Barato: son unas pocas claves y se leen una vez.
    static Politica leer();

    bool fija(const QString& clave) const { return m_valores.contains(clave); }
    QVariant valor(const QString& clave) const { return m_valores.value(clave); }
    QStringList claves() const { return m_valores.keys(); }
    bool hayAlguna() const { return !m_valores.isEmpty(); }

    // De dónde se leyó, para poder decirlo en `lemon doctor`.
    QString deDonde() const { return m_deDonde; }

    // **Solo para las pruebas.** Una rama de `HKCU` que se puede escribir sin
    // ser administrador; escribir en `HKLM` pide elevación, y una prueba que
    // exige consola elevada es una prueba que casi nunca corre.
    //
    // No es un simulacro: es la misma API del registro, las mismas claves y el
    // mismo código leyéndolas. Lo único distinto es la raíz.
    static void leerDeAquiEnLasPruebas(const QString& ruta);

private:
    QHash<QString, QVariant> m_valores;
    QString m_deDonde;
};

}  // namespace lemon
