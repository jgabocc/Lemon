// Las peticiones guardadas, los entornos y los juegos de cabeceras.
//
// Lo que nadie más puede hacer no es un cliente HTTP con pestañas —Postman
// existe y es gratis— sino que **una petición guardada sea una entrada más**: se
// escribe «crear cliente» en la barra y ahí está, junto a los archivos.
//
// ── dos caminos, ninguno obligatorio ────────────────────────────────────────
//
// Una petición puede vivir en un archivo `.lemonapi` —texto plano, se versiona
// en Git, se manda por correo, y una carpeta de ellas en un compartido de red es
// el catálogo de APIs de la empresa sin construir catálogo ninguno— o guardada
// aquí, desde la ventana, para quien no quiera archivos sueltos. Los dos valen.
//
// ── lo que NUNCA vive aquí ──────────────────────────────────────────────────
//
// **Ningún token, ninguna contraseña, ningún JWT.** Lo guardado es el *nombre*
// de la credencial; el valor está en el Almacén de Windows. Sin excepción: esto
// se puede exportar, y un archivo con un token de producción termina en un
// repositorio en dos semanas.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Saved requests, environments and header sets.
//
// **No token, no password, no JWT ever lives here.** What is stored is the
// credential's *name*; the value is in the Windows Credential Store. Without
// exception: this can be exported, and a file with a production token ends up in
// a repository within two weeks.
#pragma once

#include <QHash>
#include <QList>
#include <QString>

#include "lemon/Peticiones.h"

namespace lemon {

// Un juego de cabeceras reutilizable: `json`, `nuestra-api`, `auth-corporativo`.
// Una petición referencia uno o varios y puede sobrescribir cabeceras sueltas.
struct JuegoDeCabeceras {
    QString nombre;
    QHash<QString, QString> cabeceras;

    bool vale() const { return !nombre.isEmpty(); }
};

class PeticionesGuardadas {
public:
    // ── las peticiones ──────────────────────────────────────────────────
    static QList<Peticion_API> todas();
    static Peticion_API porNombre(const QString& nombre);
    static bool poner(const Peticion_API& cual);
    static bool quitar(const QString& nombre);

    // ── los entornos ────────────────────────────────────────────────────
    //
    // Los de fábrica en inglés —`development`, `staging`, `production`—,
    // renombrables. **La marca de producción es un interruptor, no el nombre**:
    // así funciona igual con uno llamado `prod`, `prd` o `canary`. Mirar el
    // nombre sería adivinar, y adivinar mal aquí significa disparar un `DELETE`
    // contra el sitio donde están los clientes.
    static QList<Entorno> entornos();
    static Entorno entornoPorNombre(const QString& nombre);
    static bool ponerEntorno(const Entorno& cual);
    static bool quitarEntorno(const QString& nombre);

    // ── los juegos de cabeceras ─────────────────────────────────────────
    static QList<JuegoDeCabeceras> juegos();
    static JuegoDeCabeceras juegoPorNombre(const QString& nombre);
    static bool ponerJuego(const JuegoDeCabeceras& cual);
    static bool quitarJuego(const QString& nombre);

    // Todo lo que hay que mandar, ya resuelto: los juegos que la petición
    // referencia, sus cabeceras propias encima, las galletas como una cabecera
    // `Cookie`, y las `{{variables}}` del entorno sustituidas.
    //
    // **El valor de la credencial no entra aquí.** Se manda su nombre y quien lo
    // resuelve es el proceso que sale.
    static Peticion_API comoSeDispara(const Peticion_API& cual,
                                      const Entorno& donde);
};

}  // namespace lemon
