// Junta las piezas: preferencias, tema, atajo global, bandeja, ventana,
// índice y buscador. Lemon vive aquí aunque no haya ninguna ventana abierta.
#pragma once

#include <QObject>
#include <QString>

#include <memory>

#include "lemon/Ajustes.h"
#include "lemon/Buscador.h"
#include "lemon/Escaner.h"
#include "lemon/Indice.h"
#include "lemon/LectorDeContenido.h"
#include "lemon/PuentePowerShell.h"
#include "lemon/Vigilante.h"
#include "lemon/Theme.h"
#include "lemon/plataforma/AtajoGlobal.h"
#include "lemon/plataforma/TemaSistema.h"
#include "lemon/plataforma/Volumenes.h"

class QThread;
class QTimer;

namespace lemon {

class IconoBandeja;
class Miniaturas;
class ProveedorIconos;
class VentanaLemon;
enum class Pestana;

class AplicacionLemon : public QObject {
    Q_OBJECT

public:
    explicit AplicacionLemon(QObject* padre = nullptr);
    ~AplicacionLemon() override;

    // Arranca: lee las preferencias, pinta la bandeja y toma el atajo.
    // Devuelve false solo si el sistema no ofrece bandeja, que es el único
    // caso en que Lemon no tiene dónde vivir.
    bool arrancar();

    Ajustes& ajustes() { return m_ajustes; }
    Indice& indice() { return m_indice; }
    Buscador& buscador() { return *m_buscador; }
    VentanaLemon* ventana() { return m_ventana.get(); }
    const Tema& tema() const { return m_tema; }

    // Vuelve a tomar el atajo que digan las preferencias y avisa si no pudo.
    void registrarAtajo();

    // Rehace el índice desde cero, en segundo plano.
    void revisarElIndice();

private slots:
    void alCambiarAjuste(const QString& clave, const QVariant& valor);

    // ── la sesión de comandos ───────────────────────────────────────────
    void alPedirComando(const QString& texto);
    void alSalirDeLaSesion();
    void alPedirComandoAnterior(int haciaAtras);
    void alEscribir(const QString& texto);
    void alCambiarPestana(lemon::Pestana p);
    void alAbrir(const lemon::Resultado& r);
    void alAlternarFavorito(const lemon::Resultado& r);
    void alAvanzarElEscaneo(lemon::ProgresoEscaneo estado);
    void alTerminarElEscaneo();
    void alHaberCambios(lemon::ResumenDeCambios resumen);
    void alHacerFaltaRehacer(const QString& volumen);

private:
    void recalcularTema();
    void abrirElIndice();
    void lanzarElEscaneo(bool desdeCero);
    void arrancarElVigilante();
    void arrancarElLectorDeContenido();
    // El prefijo de los comandos, tal como esté configurado.
    QString prefijoDeComandos() const;
    // ¿Lo escrito empieza por el prefijo? Devuelve lo que va después.
    bool esUnComando(const QString& texto, QString* comandoFuera = nullptr) const;
    void asegurarElPuente();
    void lanzarElComando(const QString& comando);
    void pararElLectorDeContenido();
    void volverABuscar();
    void actualizarEstadoDelIndice();
    QString textoDelEstado() const;

    Ajustes m_ajustes;
    Tema m_tema = Tema::oscuro();

    Indice m_indice;
    std::unique_ptr<Volumenes> m_volumenes;
    std::unique_ptr<Buscador> m_buscador;
    std::unique_ptr<ProveedorIconos> m_iconos;
    std::unique_ptr<Miniaturas> m_miniaturas;

    // El escaneo corre en su propio hilo: leer un disco entero no puede
    // congelar la ventana.
    QThread* m_hiloEscaneo = nullptr;
    Escaner* m_escaner = nullptr;
    bool m_escaneando = false;
    bool m_detectandoCambios = false;
    ProgresoEscaneo m_ultimoProgreso;

    // El diario de cambios se lee en su propio hilo: mirar dos discos cada
    // cuarto de segundo no puede notarse en la ventana.
    QThread* m_hiloVigilante = nullptr;
    Vigilante* m_vigilante = nullptr;
    QThread* m_hiloContenido = nullptr;
    LectorDeContenido* m_lectorContenido = nullptr;

    std::unique_ptr<PuentePowerShell> m_puente;
    // Por dónde va el usuario recorriendo el historial con las flechas.
    int m_dondeDelHistorial = -1;
    QString m_loQueEstabaEscribiendo;
    // La primera palabra del comando en curso, para reconocer su progreso.
    QString m_herramientaEnCurso;
    QTimer* m_relojDeCambios = nullptr;  // para volver de "detectando cambios…"
    QTimer* m_relojDeRecarga = nullptr;  // rehacer la copia en memoria sin molestar

    std::unique_ptr<TemaSistema> m_temaSistema;
    std::unique_ptr<AtajoGlobal> m_atajo;
    std::unique_ptr<VentanaLemon> m_ventana;
    std::unique_ptr<IconoBandeja> m_bandeja;
};

}  // namespace lemon
