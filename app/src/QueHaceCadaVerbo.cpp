#include "QueHaceCadaVerbo.h"

#include <QHash>

#include "lemon/Textos.h"

namespace lemon {

QString queHaceElVerbo(const QString& nombre) {
    // La tabla se monta una vez y se lee muchas. Las claves son las del
    // catálogo de textos, así que un verbo nuevo sin su frase no compila.
    static const QHash<QString, Txt> kCual = {
        {QStringLiteral("search"), Txt::verbo_search},
        {QStringLiteral("details"), Txt::verbo_details},
        {QStringLiteral("exists"), Txt::verbo_exists},
        {QStringLiteral("folder"), Txt::verbo_folder},
        {QStringLiteral("favorites"), Txt::verbo_favorites},
        {QStringLiteral("open"), Txt::verbo_open},
        {QStringLiteral("open_with"), Txt::verbo_open_with},
        {QStringLiteral("reveal"), Txt::verbo_reveal},
        {QStringLiteral("copy_path"), Txt::verbo_copy_path},
        {QStringLiteral("copy"), Txt::verbo_copy},
        {QStringLiteral("move"), Txt::verbo_move},
        {QStringLiteral("copy_file"), Txt::verbo_copy_file},
        {QStringLiteral("make_folder"), Txt::verbo_make_folder},
        {QStringLiteral("rename"), Txt::verbo_rename},
        {QStringLiteral("trash"), Txt::verbo_trash},
        {QStringLiteral("say"), Txt::verbo_say},
        {QStringLiteral("message"), Txt::verbo_message},
        {QStringLiteral("progress"), Txt::verbo_progress},
        {QStringLiteral("ask"), Txt::verbo_ask},
        {QStringLiteral("pick_file"), Txt::verbo_pick_file},
        {QStringLiteral("run"), Txt::verbo_run},
        {QStringLiteral("api_run"), Txt::verbo_api_run},
        {QStringLiteral("api_request"), Txt::verbo_api_request},
        {QStringLiteral("db_query"), Txt::verbo_db_query},
        {QStringLiteral("db_schema"), Txt::verbo_db_schema},
        {QStringLiteral("add_favorite"), Txt::verbo_add_favorite},
        {QStringLiteral("remove_favorite"), Txt::verbo_remove_favorite},
    };

    const auto it = kCual.constFind(nombre);
    return it == kCual.constEnd() ? QString() : T(it.value());
}

}  // namespace lemon
