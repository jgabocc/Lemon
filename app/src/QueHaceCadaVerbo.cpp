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

        // ── Lemon Pie ────────────────────────────────────────────────
        //
        // Las frases salen del mismo catalogo que todo lo demas, asi que
        // un verbo nuevo sin la suya **no compila**. Es lo que evita que
        // el autocompletado ensene media linea.
        {QStringLiteral("case"), Txt::verbo_case},
        {QStringLiteral("step_start"), Txt::verbo_step_start},
        {QStringLiteral("step_end"), Txt::verbo_step_end},
        {QStringLiteral("expected"), Txt::verbo_expected},
        {QStringLiteral("actual"), Txt::verbo_actual},
        {QStringLiteral("selectors"), Txt::verbo_selectors},
        {QStringLiteral("assert_equal"), Txt::verbo_assert_equal},
        {QStringLiteral("assert_true"), Txt::verbo_assert_true},
        {QStringLiteral("assert_contains"), Txt::verbo_assert_contains},
        {QStringLiteral("assert_match"), Txt::verbo_assert_match},
        {QStringLiteral("assert_rows"), Txt::verbo_assert_rows},
        {QStringLiteral("assert_visible"), Txt::verbo_assert_visible},
        {QStringLiteral("assert_options"), Txt::verbo_assert_options},
        {QStringLiteral("assert_selected"), Txt::verbo_assert_selected},
        {QStringLiteral("evidence_note"), Txt::verbo_evidence_note},
        {QStringLiteral("evidence_table"), Txt::verbo_evidence_table},
        {QStringLiteral("evidence_json"), Txt::verbo_evidence_json},
        {QStringLiteral("evidence_file"), Txt::verbo_evidence_file},
        {QStringLiteral("evidence_query"), Txt::verbo_evidence_query},
        {QStringLiteral("evidence_shot"), Txt::verbo_evidence_shot},
        {QStringLiteral("web_go"), Txt::verbo_web_go},
        {QStringLiteral("web_back"), Txt::verbo_web_back},
        {QStringLiteral("web_forward"), Txt::verbo_web_forward},
        {QStringLiteral("web_reload"), Txt::verbo_web_reload},
        {QStringLiteral("web_url"), Txt::verbo_web_url},
        {QStringLiteral("web_title"), Txt::verbo_web_title},
        {QStringLiteral("web_wait"), Txt::verbo_web_wait},
        {QStringLiteral("web_wait_gone"), Txt::verbo_web_wait_gone},
        {QStringLiteral("web_wait_url"), Txt::verbo_web_wait_url},
        {QStringLiteral("web_wait_idle"), Txt::verbo_web_wait_idle},
        {QStringLiteral("web_click"), Txt::verbo_web_click},
        {QStringLiteral("web_double_click"), Txt::verbo_web_double_click},
        {QStringLiteral("web_right_click"), Txt::verbo_web_right_click},
        {QStringLiteral("web_hover"), Txt::verbo_web_hover},
        {QStringLiteral("web_type"), Txt::verbo_web_type},
        {QStringLiteral("web_clear"), Txt::verbo_web_clear},
        {QStringLiteral("web_key"), Txt::verbo_web_key},
        {QStringLiteral("web_check"), Txt::verbo_web_check},
        {QStringLiteral("web_select"), Txt::verbo_web_select},
        {QStringLiteral("web_select_text"), Txt::verbo_web_select_text},
        {QStringLiteral("web_select_index"), Txt::verbo_web_select_index},
        {QStringLiteral("web_select_many"), Txt::verbo_web_select_many},
        {QStringLiteral("web_deselect"), Txt::verbo_web_deselect},
        {QStringLiteral("web_options"), Txt::verbo_web_options},
        {QStringLiteral("web_selected"), Txt::verbo_web_selected},
        {QStringLiteral("web_scroll_to"), Txt::verbo_web_scroll_to},
        {QStringLiteral("web_scroll_by"), Txt::verbo_web_scroll_by},
        {QStringLiteral("web_scroll_end"), Txt::verbo_web_scroll_end},
        {QStringLiteral("web_text"), Txt::verbo_web_text},
        {QStringLiteral("web_value"), Txt::verbo_web_value},
        {QStringLiteral("web_attr"), Txt::verbo_web_attr},
        {QStringLiteral("web_count"), Txt::verbo_web_count},
        {QStringLiteral("web_exists"), Txt::verbo_web_exists},
        {QStringLiteral("web_visible"), Txt::verbo_web_visible},
        {QStringLiteral("web_all_text"), Txt::verbo_web_all_text},
        {QStringLiteral("web_eval"), Txt::verbo_web_eval},
        {QStringLiteral("web_cookie_set"), Txt::verbo_web_cookie_set},
        {QStringLiteral("web_cookie_get"), Txt::verbo_web_cookie_get},
        {QStringLiteral("web_cookie_clear"), Txt::verbo_web_cookie_clear},
        {QStringLiteral("web_storage_set"), Txt::verbo_web_storage_set},
        {QStringLiteral("web_storage_get"), Txt::verbo_web_storage_get},
        {QStringLiteral("web_storage_clear"), Txt::verbo_web_storage_clear},
        {QStringLiteral("web_header"), Txt::verbo_web_header},
        {QStringLiteral("web_viewport"), Txt::verbo_web_viewport},
        {QStringLiteral("web_frame"), Txt::verbo_web_frame},
        {QStringLiteral("web_frame_main"), Txt::verbo_web_frame_main},
        {QStringLiteral("web_dialog"), Txt::verbo_web_dialog},
        {QStringLiteral("web_shot"), Txt::verbo_web_shot},
        {QStringLiteral("web_shot_full"), Txt::verbo_web_shot_full},
        {QStringLiteral("web_shot_element"), Txt::verbo_web_shot_element},
        {QStringLiteral("web_pdf"), Txt::verbo_web_pdf},
    };

    const auto it = kCual.constFind(nombre);
    return it == kCual.constEnd() ? QString() : T(it.value());
}

}  // namespace lemon
