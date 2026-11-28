/* Japanese engine table from CPyMO for NDS nds-v1.4.0, AGPL-3.0-or-later. */
static error_t jp_saved(char** out,int i){*out=malloc(96);if(!*out)return CPYMO_ERR_OUT_OF_MEM;sprintf(*out,"スロット%dにセーブしました",i);return CPYMO_ERR_SUCC;}
static error_t jp_failed(char** out,error_t e){const char* s=cpymo_error_message(e);*out=malloc(strlen(s)+64);if(!*out)return CPYMO_ERR_OUT_OF_MEM;sprintf(*out,"セーブ失敗: %s",s);return CPYMO_ERR_SUCC;}
static error_t jp_save_confirm(char** out,int i){*out=malloc(128);if(!*out)return CPYMO_ERR_OUT_OF_MEM;sprintf(*out,"スロット%dに\nセーブしますか？",i);return CPYMO_ERR_SUCC;}
static error_t jp_save_title(char** out,int i,const char* s){*out=malloc(strlen(s)+64);if(!*out)return CPYMO_ERR_OUT_OF_MEM;sprintf(*out,"スロット%d  %s",i,s);return CPYMO_ERR_SUCC;}
static error_t jp_auto_title(char** out,const char* s){*out=malloc(strlen(s)+64);if(!*out)return CPYMO_ERR_OUT_OF_MEM;sprintf(*out,"オートセーブ  %s",s);return CPYMO_ERR_SUCC;}
static error_t jp_load_confirm(char** out,int i){*out=malloc(128);if(!*out)return CPYMO_ERR_OUT_OF_MEM;sprintf(*out,"スロット%dを\nロードしますか？",i);return CPYMO_ERR_SUCC;}
static error_t jp_date(char** out,int m,int d){*out=malloc(64);if(!*out)return CPYMO_ERR_OUT_OF_MEM;sprintf(*out,"%d月%d日",m,d);return CPYMO_ERR_SUCC;}
static error_t jp_version(char** out,cpymo_pymo_version v){*out=malloc(384);if(!*out)return CPYMO_ERR_OUT_OF_MEM;sprintf(*out,"対応PyMOバージョンは%d.%dです。\nゲームには%d.%dが必要です。\n正常に動作しない可能性があります。",cpymo_pymo_version_current.major,cpymo_pymo_version_current.minor,v.major,v.minor);return CPYMO_ERR_SUCC;}
static const cpymo_localization jpn={
 .msgbox_ok="決定",.msgbox_cancel="キャンセル",
 .rmenu_auto="オート",.rmenu_save="セーブ",.rmenu_load="ロード",.rmenu_skip="スキップ",.rmenu_hide_window="文章を隠す",.rmenu_backlog="ログ",.rmenu_config="設定",.rmenu_restart="最初から",.rmenu_back_to_game="ゲームに戻る",
 .rmenu_restat_game_confirm_message="ゲームを最初から\nやり直しますか？",
 .config_bgmvol="BGM音量",.config_sevol="効果音音量",.config_vovol="音声音量",.config_sayspeed="文字速度",.config_fontsize="文字サイズ",.config_skip_mode="スキップ設定",
 .config_sayspeeds={"とても遅い","遅い","標準","速い","とても速い","一瞬"},.config_skip_modes={"すべて","既読のみ"},
 .save_already_save_to=jp_saved,.save_failed=jp_failed,.save_are_you_sure_save_to=jp_save_confirm,.save_title=jp_save_title,.save_auto_title=jp_auto_title,.save_are_you_sure_load=jp_load_confirm,
 .save_are_you_sure_load_auto_save="オートセーブを\nロードしますか？",.date_str=jp_date,
 .game_selector_empty="ゲームが見つかりません",.game_selector_empty_secondary="変換したゲームを\n/pymo/games/に配置してください。",
 .mo2pymo_required="このゲームにはmo2pymoパッチが必要です",.visual_help_selection="選択肢: ",.pymo_version_not_compatible_message=jp_version,.exit_confirm="ゲームを終了しますか？"
};
