// Lectura de volúmenes en Windows.
//
// La tabla maestra se lee con FSCTL_ENUM_USN_DATA sobre el propio volumen: una
// sola llamada devuelve miles de registros con nombre, número de referencia y
// referencia del padre. Un disco con un millón de archivos se recorre entero
// en un par de segundos, frente a los minutos que costaría ir carpeta por
// carpeta.
//
// Hace falta permiso de administrador, que es como Lemon se instala siempre.
//
// Lemon no toca nada del sistema: el volumen se abre en solo lectura y no se le
// cambia nada. En concreto, no se crea el diario de cambios cuando falta —eso
// seria modificar la configuracion del disco del usuario—; la tabla maestra se
// recorre igual sin el.
#include "lemon/plataforma/Volumenes.h"

#ifdef Q_OS_WIN

#include <QDir>

#include <windows.h>
#include <winioctl.h>

#include <vector>

namespace lemon {
namespace {

QDateTime deFiletime(const FILETIME& ft) {
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    if (u.QuadPart == 0) return {};
    // FILETIME cuenta en cientos de nanosegundos desde 1601.
    constexpr qint64 kUnidadesPorMs = 10000;
    constexpr qint64 kMsHasta1970 = 11644473600000LL;
    return QDateTime::fromMSecsSinceEpoch(
        static_cast<qint64>(u.QuadPart / kUnidadesPorMs) - kMsHasta1970, QTimeZone::UTC);
}

// El numero de referencia de la carpeta raiz.
//
// En NTFS una referencia no es el numero de registro a secas: lleva ademas un
// numero de secuencia en los 16 bits altos. La raiz esta siempre en el
// registro 5, pero su referencia completa no vale 5, y los registros de la
// tabla maestra traen la referencia completa. Si se comparara con un 5 pelado,
// todo lo que cuelga de la raiz quedaria huerfano y no se indexaria nada.
quint64 referenciaDeLaRaiz(const QString& letra) {
    const QString raiz = letra + QStringLiteral("\\");
    const HANDLE h = ::CreateFileW(
        reinterpret_cast<const wchar_t*>(raiz.utf16()), 0,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return 5;

    BY_HANDLE_FILE_INFORMATION info{};
    quint64 ref = 5;
    if (::GetFileInformationByHandle(h, &info))
        ref = (static_cast<quint64>(info.nFileIndexHigh) << 32) | info.nFileIndexLow;
    ::CloseHandle(h);
    return ref;
}

class LectorWin : public LectorVolumen {
public:
    LectorWin(const InfoVolumen& info, HANDLE volumen) : m_info(info), m_volumen(volumen) {}

    ~LectorWin() override {
        if (m_volumen != INVALID_HANDLE_VALUE) ::CloseHandle(m_volumen);
    }

    InfoVolumen info() const override { return m_info; }

    bool recorrerTablaMaestra(
        const std::function<bool(const RegistroArchivo&)>& porCada) override {
        if (m_volumen == INVALID_HANDLE_VALUE) return false;

        MFT_ENUM_DATA_V0 consulta{};
        consulta.StartFileReferenceNumber = 0;
        consulta.LowUsn = 0;
        consulta.HighUsn = MAXLONGLONG;

        // Un búfer grande: cuantos más registros por llamada, menos llamadas.
        std::vector<char> buffer(1u << 20);  // 1 MB
        bool alguno = false;

        for (;;) {
            DWORD devueltos = 0;
            const BOOL ok = ::DeviceIoControl(
                m_volumen, FSCTL_ENUM_USN_DATA, &consulta, sizeof(consulta),
                buffer.data(), static_cast<DWORD>(buffer.size()), &devueltos, nullptr);
            if (!ok) {
                const DWORD err = ::GetLastError();
                // Cuando ya no queda nada, Windows contesta que no hay más datos.
                if (err == ERROR_HANDLE_EOF) return true;
                return alguno;  // se leyó parte: mejor eso que nada
            }
            if (devueltos <= sizeof(USN)) return true;

            // Los primeros ocho bytes dicen por dónde seguir.
            consulta.StartFileReferenceNumber =
                *reinterpret_cast<const DWORDLONG*>(buffer.data());

            const char* p = buffer.data() + sizeof(USN);
            const char* fin = buffer.data() + devueltos;
            while (p + sizeof(USN_RECORD_V2) <= fin) {
                const auto* reg = reinterpret_cast<const USN_RECORD_V2*>(p);
                if (reg->RecordLength == 0) break;

                RegistroArchivo r;
                r.ref = reg->FileReferenceNumber;
                r.refPadre = reg->ParentFileReferenceNumber;
                r.atributos = reg->FileAttributes;
                r.nombre = QString::fromWCharArray(
                    reinterpret_cast<const wchar_t*>(p + reg->FileNameOffset),
                    reg->FileNameLength / static_cast<int>(sizeof(wchar_t)));

                alguno = true;
                if (!porCada(r)) return true;
                p += reg->RecordLength;
            }
        }
    }

    bool detallesDe(const QString& rutaCarpeta,
                    const std::function<void(const DetalleArchivo&)>& porCada) override {
        // Una sola enumeración por carpeta devuelve el peso y las fechas de
        // todo lo que hay dentro. FindExInfoBasic evita que Windows calcule el
        // nombre corto 8.3, que aquí no le importa a nadie.
        QString patron = rutaCarpeta;
        if (!patron.endsWith(QLatin1Char('\\'))) patron += QLatin1Char('\\');
        patron += QLatin1Char('*');

        WIN32_FIND_DATAW datos{};
        const HANDLE h = ::FindFirstFileExW(
            reinterpret_cast<const wchar_t*>(patron.utf16()), FindExInfoBasic, &datos,
            FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (h == INVALID_HANDLE_VALUE) return false;

        do {
            const QString nombre = QString::fromWCharArray(datos.cFileName);
            if (nombre == QLatin1String(".") || nombre == QLatin1String("..")) continue;

            DetalleArchivo d;
            d.nombre = nombre;
            d.directorio = (datos.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            d.tamano = d.directorio
                           ? 0
                           : (static_cast<qint64>(datos.nFileSizeHigh) << 32)
                                 | datos.nFileSizeLow;
            d.creado = deFiletime(datos.ftCreationTime);
            d.modificado = deFiletime(datos.ftLastWriteTime);
            porCada(d);
        } while (::FindNextFileW(h, &datos));

        ::FindClose(h);
        return true;
    }

    EstadoDiario estadoDelDiario() override {
        EstadoDiario e;
        if (m_volumen == INVALID_HANDLE_VALUE) return e;

        USN_JOURNAL_DATA_V0 datos{};
        DWORD devueltos = 0;
        if (!::DeviceIoControl(m_volumen, FSCTL_QUERY_USN_JOURNAL, nullptr, 0, &datos,
                               sizeof(datos), &devueltos, nullptr))
            return e;

        e.existe = true;
        e.id = datos.UsnJournalID;
        e.primeraUsn = datos.FirstUsn;
        e.siguienteUsn = datos.NextUsn;
        return e;
    }

    bool leerCambios(qint64 desdeUsn,
                     const std::function<bool(const CambioArchivo&)>& porCada,
                     qint64* siguiente, int comoMucho = 0) override {
        if (m_volumen == INVALID_HANDLE_VALUE) return false;
        const EstadoDiario estado = estadoDelDiario();
        if (!estado.existe) return false;

        READ_USN_JOURNAL_DATA_V0 consulta{};
        consulta.StartUsn = desdeUsn;
        consulta.ReasonMask = 0xFFFFFFFF;
        consulta.ReturnOnlyOnClose = 0;
        consulta.Timeout = 0;   // sin esperar: quien llama decide cada cuánto mira
        consulta.BytesToWaitFor = 0;
        consulta.UsnJournalID = estado.id;

        std::vector<char> buffer(1u << 18);  // 256 KB
        qint64 hasta = desdeUsn;
        int leidos = 0;

        for (;;) {
            if (comoMucho > 0 && leidos >= comoMucho) break;
            DWORD devueltos = 0;
            if (!::DeviceIoControl(m_volumen, FSCTL_READ_USN_JOURNAL, &consulta,
                                   sizeof(consulta), buffer.data(),
                                   static_cast<DWORD>(buffer.size()), &devueltos,
                                   nullptr))
                break;
            if (devueltos <= sizeof(USN)) break;

            // Los primeros ocho bytes dicen por dónde seguir.
            hasta = *reinterpret_cast<const USN*>(buffer.data());
            consulta.StartUsn = hasta;

            const char* p = buffer.data() + sizeof(USN);
            const char* fin = buffer.data() + devueltos;
            bool seguir = true;
            while (p + sizeof(USN_RECORD_V2) <= fin) {
                const auto* reg = reinterpret_cast<const USN_RECORD_V2*>(p);
                if (reg->RecordLength == 0) break;

                ++leidos;

                CambioArchivo c;
                c.ref = reg->FileReferenceNumber;
                c.refPadre = reg->ParentFileReferenceNumber;
                c.atributos = reg->FileAttributes;
                c.razones = reg->Reason;
                c.nombre = QString::fromWCharArray(
                    reinterpret_cast<const wchar_t*>(p + reg->FileNameOffset),
                    reg->FileNameLength / static_cast<int>(sizeof(wchar_t)));

                if (!porCada(c)) {
                    seguir = false;
                    break;
                }
                p += reg->RecordLength;
            }
            if (!seguir) break;
            // Nada nuevo: ya se llegó al final.
            if (devueltos <= sizeof(USN) + sizeof(USN_RECORD_V2)) break;
        }

        if (siguiente) *siguiente = hasta;
        return true;
    }

    quint64 referenciaDe(const QString& ruta) override {
        if (ruta.isEmpty()) return 0;

        const QString nativa = QDir::toNativeSeparators(ruta);
        const HANDLE h = ::CreateFileW(
            reinterpret_cast<const wchar_t*>(nativa.utf16()), 0,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
            OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        if (h == INVALID_HANDLE_VALUE) return 0;

        BY_HANDLE_FILE_INFORMATION info{};
        quint64 ref = 0;
        if (::GetFileInformationByHandle(h, &info))
            ref = (static_cast<quint64>(info.nFileIndexHigh) << 32) | info.nFileIndexLow;
        ::CloseHandle(h);
        return ref;
    }

    QString rutaDeReferencia(quint64 ref) override {
        if (m_volumen == INVALID_HANDLE_VALUE || ref == 0) return {};

        // Se abre por su número de referencia, que es lo único que da el
        // diario, y se le pregunta al sistema cómo se llama ahora.
        FILE_ID_DESCRIPTOR id{};
        id.dwSize = sizeof(id);
        id.Type = FileIdType;
        id.FileId.QuadPart = static_cast<LONGLONG>(ref);

        const HANDLE h = ::OpenFileById(
            m_volumen, &id, FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
            FILE_FLAG_BACKUP_SEMANTICS);
        if (h == INVALID_HANDLE_VALUE) return {};

        std::vector<wchar_t> buffer(4096);
        const DWORD largo = ::GetFinalPathNameByHandleW(
            h, buffer.data(), static_cast<DWORD>(buffer.size() - 1), VOLUME_NAME_DOS);
        ::CloseHandle(h);
        if (largo == 0 || largo >= buffer.size()) return {};

        QString ruta = QString::fromWCharArray(buffer.data(), static_cast<int>(largo));
        // Viene con el prefijo de rutas largas de Windows —\\?\—, que al
        // usuario no le dice nada y además rompe las comparaciones con el
        // resto del índice.
        if (ruta.startsWith(QLatin1String("\\\\?\\UNC\\")))
            ruta = QLatin1String("\\\\") + ruta.mid(8);
        else if (ruta.startsWith(QLatin1String("\\\\?\\")))
            ruta.remove(0, 4);
        return ruta;
    }

private:
    InfoVolumen m_info;
    HANDLE m_volumen = INVALID_HANDLE_VALUE;
};

class VolumenesWin : public Volumenes {
public:
    QList<InfoVolumen> listar() const override {
        QList<InfoVolumen> r;
        const DWORD mascara = ::GetLogicalDrives();
        for (int i = 0; i < 26; ++i) {
            if (!(mascara & (1u << i))) continue;
            const QString letra = QString(QLatin1Char('A' + i)) + QLatin1Char(':');
            const QString raiz = letra + QLatin1Char('\\');

            const UINT tipo =
                ::GetDriveTypeW(reinterpret_cast<const wchar_t*>(raiz.utf16()));
            // Solo los discos internos. Las unidades de red y las de CD no
            // tienen tabla maestra propia, y las extraíbles se dejan fuera a
            // propósito: van y vienen, y un pendrive que se desconecta dejaría
            // el índice lleno de rutas que ya no existen.
            if (tipo != DRIVE_FIXED) continue;

            InfoVolumen info;
            info.letra = letra;

            wchar_t etiqueta[MAX_PATH + 1] = {};
            wchar_t sistema[MAX_PATH + 1] = {};
            if (::GetVolumeInformationW(reinterpret_cast<const wchar_t*>(raiz.utf16()),
                                        etiqueta, MAX_PATH, nullptr, nullptr, nullptr,
                                        sistema, MAX_PATH)) {
                info.etiqueta = QString::fromWCharArray(etiqueta);
                info.sistemaArchivos = QString::fromWCharArray(sistema);
            } else {
                continue;  // no está lista: una tarjeta que no hay, por ejemplo
            }

            ULARGE_INTEGER libres{}, totales{};
            if (::GetDiskFreeSpaceExW(reinterpret_cast<const wchar_t*>(raiz.utf16()),
                                      nullptr, &totales, &libres)) {
                info.bytesTotales = static_cast<qint64>(totales.QuadPart);
                info.bytesLibres = static_cast<qint64>(libres.QuadPart);
            }
            info.refRaiz = referenciaDeLaRaiz(letra);
            r.append(info);
        }
        return r;
    }

    std::unique_ptr<LectorVolumen> abrir(const QString& letra) const override {
        InfoVolumen elegida;
        bool encontrada = false;
        for (const InfoVolumen& v : listar()) {
            if (v.letra.compare(letra.left(2), Qt::CaseInsensitive) == 0) {
                elegida = v;
                encontrada = true;
                break;
            }
        }
        if (!encontrada) return nullptr;

        // Leer la tabla maestra exige administrador. Si no se puede abrir el
        // volumen se devuelve igualmente el lector: recorrer la tabla dirá que
        // no, pero el segundo pase —el de pesos y fechas— no necesita permisos
        // y puede seguir haciendo su trabajo.
        const QString ruta = QStringLiteral("\\\\.\\") + elegida.letra;
        const HANDLE h = ::CreateFileW(
            reinterpret_cast<const wchar_t*>(ruta.utf16()), GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);

        return std::make_unique<LectorWin>(elegida, h);
    }
};

}  // namespace

std::unique_ptr<Volumenes> crearVolumenes() {
    return std::make_unique<VolumenesWin>();
}

}  // namespace lemon

#endif  // Q_OS_WIN
