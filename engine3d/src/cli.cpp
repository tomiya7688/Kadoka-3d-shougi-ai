// 三次元将棋の1行1コマンド対話型 CLI の実装です。
// 局面は run_cli の中で保持し、ルールは legal_moves・apply_move に任せて再実装しません。

#include "kadoka/shogi3d/cli.hpp"

#include <cctype>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "kadoka/shogi3d/apply_move.hpp"
#include "kadoka/shogi3d/board_render.hpp"
#include "kadoka/shogi3d/initial_position.hpp"
#include "kadoka/shogi3d/legal_moves.hpp"
#include "kadoka/shogi3d/notation.hpp"
#include "kadoka/shogi3d/position.hpp"
#include "kadoka/shogi3d/position_json.hpp"
#include "kadoka/shogi3d/types.hpp"

namespace kadoka::shogi3d {

namespace {

// {
//   "責務": {"trim": "文字列の前後の空白（改行を含む）を取り除く"},
//   "処理": ["先頭と末尾の空白類の文字を取り除く"],
//   "引数": {"text": "取り除く対象の文字列"},
//   "戻り値": {"trimmed": "前後の空白を除いた文字列"},
//   "副作用": "なし"
// }
std::string trim(std::string_view text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return std::string(text.substr(begin, end - begin));
}

// {
//   "責務": {"split_words": "1行を空白で区切った語の列にする"},
//   "処理": ["前後の空白を除き、空白類の文字の連続で区切る"],
//   "引数": {"line": "分割する1行"},
//   "戻り値": {"words": "区切った語の列。空行なら空の列"},
//   "副作用": "なし"
// }
std::vector<std::string> split_words(std::string_view line) {
    std::vector<std::string> words;
    std::string current;
    for (const char c : line) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!current.empty()) {
                words.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) {
        words.push_back(current);
    }
    return words;
}

// {
//   "責務": {"color_name": "手番の色を表示用の日本語にする"},
//   "処理": ["先手は「先手」、後手は「後手」を返す"],
//   "引数": {"color": "表示する色"},
//   "戻り値": {"name": "表示用の名前"},
//   "副作用": "なし"
// }
std::string color_name(Color color) {
    return color == Color::Black ? "先手" : "後手";
}

// {
//   "責務": {"show_position": "局面の手番と9層の盤面を出力へ書く"},
//   "処理": [
//     "1行目に「手番: 先手」または「手番: 後手」を書く",
//     "続けて render_board_text の盤面表示を書く"
//   ],
//   "引数": {
//     "pos": "表示する局面",
//     "out": "書き出す出力ストリーム"
//   },
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "out へ書き出す",
//   "補足": "同じ局面からは常に同じ出力になる"
// }
void show_position(const Position3D& pos, std::ostream& out) {
    out << "手番: " << color_name(pos.side_to_move()) << "\n";
    out << render_board_text(pos);
}

// {
//   "責務": {"print_moves": "手番側の合法手を記法で1行ずつ出力へ書く"},
//   "処理": [
//     "legal_moves の返す順に各手を求める",
//     "各手を format_move の記法にして1行に1手ずつ書く"
//   ],
//   "引数": {
//     "pos": "合法手を列挙する局面",
//     "out": "書き出す出力ストリーム"
//   },
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "out へ書き出す",
//   "補足": "合法手が無ければ何も書かない"
// }
void print_moves(const Position3D& pos, std::ostream& out) {
    for (const Move3D& move : legal_moves(pos)) {
        out << format_move(move) << "\n";
    }
}

// {
//   "責務": {"print_help": "使えるコマンドを1行に1つずつ出力へ書く"},
//   "処理": [
//     "show・moves・move・resign・save・quit・help の順に、書式と説明を1行ずつ書く"
//   ],
//   "引数": {"out": "書き出す出力ストリーム"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "out へ書き出す",
//   "補足": "局面に依存せず、常に同じ出力になる"
// }
void print_help(std::ostream& out) {
    out << "show: 現在の局面を表示します\n";
    out << "moves: 手番側の合法手を一覧にします\n";
    out << "move <着手>: 着手を適用します\n";
    out << "resign: 手番側が投了し、対局を終えます\n";
    out << "save <パス>: 現在の局面を新しいファイルへ保存します\n";
    out << "quit: 対局を記録せず終了します\n";
    out << "help: このコマンド一覧を表示します\n";
}

// {
//   "責務": {"play_move": "着手記法の文字列を読み、合法手なら局面へ適用する"},
//   "処理": [
//     "parse_move で記法を読み、失敗なら理由をエラー行にして終了する",
//     "legal_moves の中から format_move が一致する手を探す",
//     "見つかった合法手を apply_move で適用し、局面を新しい値に置き換える"
//   ],
//   "引数": {
//     "pos": "着手を適用する局面。成功時だけ書き換える",
//     "text": "着手記法の文字列",
//     "out": "結果とエラーを書く出力ストリーム"
//   },
//   "戻り値": {"applied": "着手を適用できたら true"},
//   "副作用": "成功時は pos を書き換え、out へ結果を書く。失敗時は pos を変えない",
//   "エラー": "形式の誤り・非合法手は「エラー: 」の行を out へ書いて false を返す"
// }
bool play_move(Position3D& pos, std::string_view text, std::ostream& out) {
    std::string reason;
    const std::optional<Move3D> parsed = parse_move(text, &reason);
    if (!parsed) {
        out << "エラー: " << reason << "\n";
        return false;
    }
    const std::string wanted = format_move(*parsed);
    for (const Move3D& move : legal_moves(pos)) {
        if (format_move(move) != wanted) {
            continue;
        }
        const std::optional<Position3D> next = apply_move(pos, move);
        if (!next) {
            // 合法手として列挙された手は適用できるはずのため、ここには来ない想定の防御です。
            out << "エラー: 着手を適用できませんでした: " << wanted << "\n";
            return false;
        }
        pos = *next;
        out << "着手: " << wanted << "\n";
        return true;
    }
    out << "エラー: 合法手ではありません: " << wanted << "\n";
    return false;
}

// {
//   "責務": {"save_position": "現在の局面を position_json の形式でファイルへ書く"},
//   "処理": [
//     "保存先が既に存在すれば、上書きせず失敗する",
//     "to_json の1行の JSON に改行を付けてファイルへ書く"
//   ],
//   "引数": {
//     "pos": "保存する局面",
//     "path": "保存先のファイルパス",
//     "out": "結果とエラーを書く出力ストリーム"
//   },
//   "戻り値": {"saved": "保存に成功したら true"},
//   "副作用": "成功時はファイルを新規に作成する。結果を out へ書く",
//   "エラー": "保存先が既に存在する・開けない場合は「エラー: 」の行を out へ書いて false を返す"
// }
bool save_position(const Position3D& pos, const std::string& path, std::ostream& out) {
    std::error_code ec;
    if (std::filesystem::exists(path, ec)) {
        out << "エラー: 保存先が既に存在するため上書きしません: " << path << "\n";
        return false;
    }
    std::ofstream file(path);
    if (!file) {
        out << "エラー: 保存先を開けません: " << path << "\n";
        return false;
    }
    file << to_json(pos) << "\n";
    if (!file) {
        out << "エラー: 保存に失敗しました: " << path << "\n";
        return false;
    }
    out << "保存しました: " << path << "\n";
    return true;
}

}  // namespace

// {
//   "責務": {"run_cli": "標準入力の1行1コマンドを読み、局面を保持したまま処理して結果を出力へ書く"},
//   "処理": [
//     "先手番の初期局面を作り、それを現在の局面として保持する",
//     "入力を1行ずつ読み、前後の空白を取り除く。空行は無視する",
//     "先頭の語でコマンドを判定し、show・moves・move・resign・save・quit・help のいずれかを実行する",
//     "未知のコマンドや引数の誤りは、エラー行を出力へ書いて読み続ける",
//     "resign を読んだら投了を記録して終了し、quit を読んだら対局を記録せず終了し、入力の終わりでも終了する"
//   ],
//   "引数": {
//     "in": "コマンドを読む入力ストリーム（1行1コマンド）",
//     "out": "局面・合法手・結果・エラーを書く出力ストリーム"
//   },
//   "戻り値": {"exit_code": "正常終了（resign・quit または入力の終わり）なら 0"},
//   "副作用": "out へ書き出す。save コマンドはファイルを作成する",
//   "エラー": "コマンドの失敗は例外を投げず、「エラー: 」で始まる行を out へ書く",
//   "補足": {
//     "局面の不変": "不正な move は局面を変更しない",
//     "保存": "save は既存のファイルを上書きせず、既にあれば失敗行を出す（設計書の既定値に従う）",
//     "棋譜": "save は position_json の形式で現在の局面を1行の JSON として書く"
//   }
// }
int run_cli(std::istream& in, std::ostream& out) {
    Position3D pos = make_initial_position();

    std::string raw;
    while (std::getline(in, raw)) {
        const std::vector<std::string> words = split_words(trim(raw));
        if (words.empty()) {
            continue;
        }
        const std::string& command = words[0];
        const std::size_t argc = words.size() - 1;

        if (command == "show") {
            if (argc != 0) {
                out << "エラー: show は引数を取りません\n";
                continue;
            }
            show_position(pos, out);
        } else if (command == "moves") {
            if (argc != 0) {
                out << "エラー: moves は引数を取りません\n";
                continue;
            }
            print_moves(pos, out);
        } else if (command == "move") {
            if (argc != 1) {
                out << "エラー: move には着手を1つ指定してください\n";
                continue;
            }
            play_move(pos, words[1], out);
        } else if (command == "resign") {
            if (argc != 0) {
                out << "エラー: resign は引数を取りません\n";
                continue;
            }
            // 投了した側の負けとして記録し、対局を終えます。
            out << "投了: " << color_name(pos.side_to_move()) << "の投了です。"
                << color_name(opposite(pos.side_to_move())) << "の勝ちです\n";
            return 0;
        } else if (command == "quit") {
            if (argc != 0) {
                out << "エラー: quit は引数を取りません\n";
                continue;
            }
            // 対局は記録せず、その場で終了します。
            return 0;
        } else if (command == "help") {
            if (argc != 0) {
                out << "エラー: help は引数を取りません\n";
                continue;
            }
            print_help(out);
        } else if (command == "save") {
            if (argc != 1) {
                out << "エラー: save には保存先のパスを1つ指定してください\n";
                continue;
            }
            save_position(pos, words[1], out);
        } else {
            out << "エラー: 未知のコマンドです: " << command << "\n";
        }
    }
    return 0;
}

}  // namespace kadoka::shogi3d
