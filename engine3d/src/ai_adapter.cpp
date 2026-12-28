// ai_adapter.hpp の Adapter を実装します。
// JSON は既存の json を使わず、この文書の範囲で必要な最小限の走査だけを自前で行います。
// 不正な入力は例外を投げず、理由付きで拒否します。

#include "kadoka/shogi3d/ai_adapter.hpp"

#include <cerrno>
#include <charconv>
#include <chrono>
#include <csignal>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <sched.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

namespace kadoka::shogi3d {

namespace {

// JSON のネストを追うときの深さの上限です（スタック溢れを防ぐため）。
constexpr int kMaxJsonDepth = 64;

// {
//   "責務": {"set_error": "理由の出力先へ日本語の理由を書き込む"},
//   "処理": ["error が nullptr でなければ message を代入する"],
//   "引数": {"error": "出力先。nullptr 可", "message": "書き込む理由"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "error が nullptr でなければ、その文字列を書き換える"
// }
void set_error(std::string* error, const char* message) {
    if (error != nullptr) {
        *error = message;
    }
}

// 子プロセスが exec 前に失敗した段階の値です（1: setrlimit、2: unshare、3: execve）。
constexpr int kChildStageRlimit = 1;
constexpr int kChildStageUnshare = 2;
constexpr int kChildStageExec = 3;

// {
//   "責務": {"ChildFailure": "子プロセスが exec 前に失敗した段階と errno を親へ伝える"},
//   "フィールド": {
//     "stage": "失敗した段階（kChildStageRlimit・kChildStageUnshare・kChildStageExec のいずれか）",
//     "err": "失敗時の errno"
//   },
//   "補足": {"用途": "exec 失敗報告用の pipe で渡す。固定長の整数だけを持ち、子では確保をしない"}
// }
struct ChildFailure {
    int stage;  // 失敗した段階
    int err;    // 失敗時の errno
};

// {
//   "責務": {"skip_ws": "JSON の空白（空白・タブ）を読み飛ばす"},
//   "処理": ["pos が空白である間、pos を進める"],
//   "引数": {"s": "走査する文字列", "pos": "現在位置。進んだ位置で更新する"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "pos を書き換える"
// }
void skip_ws(std::string_view s, std::size_t& pos) {
    while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t')) {
        ++pos;
    }
}

// {
//   "責務": {"parse_string_token": "pos の位置の JSON 文字列を読み、エスケープを解いて返す"},
//   "処理": [
//     "先頭が引用符であることを確かめる",
//     "\\\" \\\\ \\/ \\b \\f \\n \\r \\t を解く。\\u などそれ以外のエスケープは拒否する",
//     "制御文字（0x20 未満）を含むと拒否する",
//     "閉じ引用符が無ければ閉じていないとして拒否する"
//   ],
//   "引数": {
//     "s": "走査する文字列",
//     "pos": "文字列の先頭。読み終えた後は閉じ引用符の次を指す",
//     "out": "解いた文字列の出力先。nullptr 可",
//     "error": "拒否した理由の出力先。nullptr 可"
//   },
//   "戻り値": {"ok": "読めたら true"},
//   "エラー": "不正なら false を返し、error に理由を入れる",
//   "副作用": "pos と out と error を書き換える"
// }
bool parse_string_token(std::string_view s, std::size_t& pos, std::string* out, std::string* error) {
    if (pos >= s.size() || s[pos] != '"') {
        set_error(error, "文字列の開始引用符がありません");
        return false;
    }
    ++pos;
    std::string value;
    while (pos < s.size()) {
        const char c = s[pos];
        if (c == '"') {
            ++pos;
            if (out != nullptr) {
                *out = std::move(value);
            }
            return true;
        }
        if (static_cast<unsigned char>(c) < 0x20) {
            set_error(error, "文字列に制御文字が含まれています");
            return false;
        }
        if (c == '\\') {
            if (pos + 1 >= s.size()) {
                break;
            }
            const char e = s[pos + 1];
            switch (e) {
            case '"': value.push_back('"'); break;
            case '\\': value.push_back('\\'); break;
            case '/': value.push_back('/'); break;
            case 'b': value.push_back('\b'); break;
            case 'f': value.push_back('\f'); break;
            case 'n': value.push_back('\n'); break;
            case 'r': value.push_back('\r'); break;
            case 't': value.push_back('\t'); break;
            default:
                set_error(error, "未対応のエスケープがあります");
                return false;
            }
            pos += 2;
            continue;
        }
        value.push_back(c);
        ++pos;
    }
    set_error(error, "文字列が閉じていません");
    return false;
}

// {
//   "責務": {"skip_value": "pos の位置にある JSON の値を1つ読み飛ばす"},
//   "処理": [
//     "文字列は parse_string_token で読む",
//     "オブジェクトと配列は、キーと値を再帰的に読みながら対応する閉じ括弧まで進む",
//     "それ以外は英数字と記号の連続を1つの語として読む（数値や真偽値の意味は呼び出し側で確かめる）"
//   ],
//   "引数": {
//     "s": "走査する文字列",
//     "pos": "値の先頭（空白を読み飛ばした後の位置）。読み終えた後は値の次を指す",
//     "depth": "現在のネストの深さ",
//     "error": "拒否した理由の出力先。nullptr 可"
//   },
//   "戻り値": {"ok": "値を読めたら true"},
//   "エラー": "閉じていない・深すぎる・空の値は false を返し、error に理由を入れる",
//   "副作用": "pos と error を書き換える"
// }
bool skip_value(std::string_view s, std::size_t& pos, int depth, std::string* error) {
    if (depth > kMaxJsonDepth) {
        set_error(error, "JSON のネストが深すぎます");
        return false;
    }
    skip_ws(s, pos);
    if (pos >= s.size()) {
        set_error(error, "値がありません（JSON が閉じていません）");
        return false;
    }
    const char c = s[pos];
    if (c == '"') {
        return parse_string_token(s, pos, nullptr, error);
    }
    if (c == '{' || c == '[') {
        const char close = (c == '{') ? '}' : ']';
        ++pos;
        skip_ws(s, pos);
        if (pos < s.size() && s[pos] == close) {
            ++pos;
            return true;
        }
        while (true) {
            if (c == '{') {
                if (!parse_string_token(s, pos, nullptr, error)) {
                    return false;
                }
                skip_ws(s, pos);
                if (pos >= s.size() || s[pos] != ':') {
                    set_error(error, "キーの後に ':' がありません");
                    return false;
                }
                ++pos;
            }
            if (!skip_value(s, pos, depth + 1, error)) {
                return false;
            }
            skip_ws(s, pos);
            if (pos >= s.size()) {
                set_error(error, "JSON が閉じていません");
                return false;
            }
            if (s[pos] == ',') {
                ++pos;
                skip_ws(s, pos);
                continue;
            }
            if (s[pos] == close) {
                ++pos;
                return true;
            }
            set_error(error, "区切りの ',' または閉じ括弧がありません");
            return false;
        }
    }
    // 数値・真偽値・null などの語を読む。意味の検証は呼び出し側で行う。
    const std::size_t start = pos;
    while (pos < s.size()) {
        const char t = s[pos];
        const bool word_char = (t >= '0' && t <= '9') || (t >= 'a' && t <= 'z') ||
                               (t >= 'A' && t <= 'Z') || t == '-' || t == '+' || t == '.';
        if (!word_char) {
            break;
        }
        ++pos;
    }
    if (pos == start) {
        set_error(error, "不正な文字があります");
        return false;
    }
    return true;
}

// {
//   "責務": {"ObjectMember": "トップレベルのオブジェクトの1つのメンバー（キーと値の生の文字列）を表す"},
//   "フィールド": {
//     "key": "デコード済みのキー",
//     "value": "値の生の文字列（前後の空白を含まない）"
//   }
// }
struct ObjectMember {
    std::string key;        // キー
    std::string_view value; // 値の生の文字列
};

// {
//   "責務": {"parse_object_members": "1行の JSON オブジェクトをトップレベルのメンバーに分ける"},
//   "処理": [
//     "先頭が '{'、対応する '}' で終わり、その後に余分な文字が無いことを確かめる",
//     "各メンバーのキーと値の範囲を skip_value で求める",
//     "同じキーが2回現れたら拒否する"
//   ],
//   "引数": {
//     "line": "1行の JSON 文字列（改行を含まない）",
//     "members": "読み取ったメンバーの出力先。既存の内容は消す",
//     "error": "拒否した理由の出力先。nullptr 可"
//   },
//   "戻り値": {"ok": "オブジェクトとして読めたら true"},
//   "エラー": "不正なら false を返し、error に理由を入れる",
//   "副作用": "members と error を書き換える"
// }
bool parse_object_members(std::string_view line, std::vector<ObjectMember>& members,
                          std::string* error) {
    members.clear();
    std::size_t pos = 0;
    skip_ws(line, pos);
    if (pos >= line.size() || line[pos] != '{') {
        set_error(error, "JSON オブジェクトではありません");
        return false;
    }
    ++pos;
    skip_ws(line, pos);
    if (pos < line.size() && line[pos] == '}') {
        ++pos;
    } else {
        while (true) {
            std::string key;
            if (!parse_string_token(line, pos, &key, error)) {
                return false;
            }
            skip_ws(line, pos);
            if (pos >= line.size() || line[pos] != ':') {
                set_error(error, "キーの後に ':' がありません");
                return false;
            }
            ++pos;
            skip_ws(line, pos);
            const std::size_t value_begin = pos;
            if (!skip_value(line, pos, 1, error)) {
                return false;
            }
            for (const ObjectMember& m : members) {
                if (m.key == key) {
                    set_error(error, "同じキーが重複しています");
                    return false;
                }
            }
            members.push_back(ObjectMember{std::move(key), line.substr(value_begin, pos - value_begin)});
            skip_ws(line, pos);
            if (pos >= line.size()) {
                set_error(error, "JSON が閉じていません");
                return false;
            }
            if (line[pos] == ',') {
                ++pos;
                skip_ws(line, pos);
                continue;
            }
            if (line[pos] == '}') {
                ++pos;
                break;
            }
            set_error(error, "区切りの ',' または '}' がありません");
            return false;
        }
    }
    skip_ws(line, pos);
    if (pos != line.size()) {
        set_error(error, "JSON の後に余分な文字があります");
        return false;
    }
    return true;
}

// {
//   "責務": {"find_member": "メンバー一覧からキーに一致するものを探す"},
//   "処理": ["キーが一致する最初のメンバーへのポインタを返す。無ければ nullptr"],
//   "引数": {"members": "探す対象", "key": "探すキー"},
//   "戻り値": {"member": "一致したメンバーへのポインタ。無ければ nullptr"},
//   "副作用": "なし"
// }
const ObjectMember* find_member(const std::vector<ObjectMember>& members, std::string_view key) {
    for (const ObjectMember& m : members) {
        if (m.key == key) {
            return &m;
        }
    }
    return nullptr;
}

// {
//   "責務": {"parse_int64": "生の値が JSON の整数（-?(0|[1-9][0-9]*)）であれば数値にする"},
//   "処理": ["形式を確かめてから from_chars で変換し、範囲外や余りを拒否する"],
//   "引数": {"text": "値の生の文字列", "out": "変換結果の出力先"},
//   "戻り値": {"ok": "整数として読めたら true"},
//   "副作用": "out を書き換える（失敗時は変更しない）"
// }
bool parse_int64(std::string_view text, std::int64_t& out) {
    std::size_t i = 0;
    if (i < text.size() && text[i] == '-') {
        ++i;
    }
    if (i >= text.size()) {
        return false;
    }
    if (text[i] == '0' && text.size() - i > 1) {
        return false;
    }
    for (std::size_t j = i; j < text.size(); ++j) {
        if (text[j] < '0' || text[j] > '9') {
            return false;
        }
    }
    std::int64_t value = 0;
    const char* first = text.data();
    const char* last = text.data() + text.size();
    const auto result = std::from_chars(first, last, value);
    if (result.ec != std::errc{} || result.ptr != last) {
        return false;
    }
    out = value;
    return true;
}

// {
//   "責務": {"parse_square": "x,y,z の1マス分の文字列を座標にする"},
//   "処理": [
//     "カンマで3つに分け、各成分が1桁以上の10進数であることを確かめる",
//     "各成分が 1..9 の範囲にあることを確かめる"
//   ],
//   "引数": {"text": "1マス分の文字列", "out": "座標の出力先"},
//   "戻り値": {"ok": "座標として読めたら true"},
//   "副作用": "out を書き換える（失敗時は変更しない）"
// }
bool parse_square(std::string_view text, Square3D& out) {
    int parts[3] = {0, 0, 0};
    std::size_t start = 0;
    for (int k = 0; k < 3; ++k) {
        std::size_t end = (k < 2) ? text.find(',', start) : text.size();
        if (end == std::string_view::npos) {
            return false;
        }
        const std::string_view part = text.substr(start, end - start);
        if (part.empty() || part.size() > 1 || part[0] < '1' || part[0] > '9') {
            return false;
        }
        parts[k] = part[0] - '0';
        start = end + 1;
    }
    out = Square3D{static_cast<std::uint8_t>(parts[0]), static_cast<std::uint8_t>(parts[1]),
                   static_cast<std::uint8_t>(parts[2])};
    return true;
}

// {
//   "責務": {"parse_move_text": "x,y,z-x,y,z の着手文字列を移動元と移動先にする"},
//   "処理": ["'-' で移動元と移動先に分け、それぞれ parse_square で解く"],
//   "引数": {"text": "着手の文字列", "from": "移動元の出力先", "to": "移動先の出力先"},
//   "戻り値": {"ok": "着手として読めたら true"},
//   "副作用": "from と to を書き換える（失敗時は変更しない）"
// }
bool parse_move_text(std::string_view text, Square3D& from, Square3D& to) {
    const std::size_t dash = text.find('-');
    if (dash == std::string_view::npos) {
        return false;
    }
    Square3D f{1, 1, 1};
    Square3D t{1, 1, 1};
    if (!parse_square(text.substr(0, dash), f) || !parse_square(text.substr(dash + 1), t)) {
        return false;
    }
    from = f;
    to = t;
    return true;
}

// {
//   "責務": {"has_newline": "文字列が改行（LF・CR）を含むかを判定する"},
//   "処理": ["LF または CR を1文字でも含めば true"],
//   "引数": {"s": "判定する文字列"},
//   "戻り値": {"found": "改行を含めば true"},
//   "副作用": "なし"
// }
bool has_newline(std::string_view s) {
    return s.find_first_of("\n\r") != std::string_view::npos;
}

// {
//   "責務": {"now_steady_ms": "単調時計の現在時刻をミリ秒で返す"},
//   "処理": ["std::chrono::steady_clock の現在値をミリ秒に換算する"],
//   "戻り値": {"ms": "単調時計の現在時刻（ミリ秒）"},
//   "副作用": "なし"
// }
std::int64_t now_steady_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// {
//   "責務": {"set_nonblocking": "fd を非ブロッキングにする"},
//   "処理": ["fcntl で O_NONBLOCK を追加する"],
//   "引数": {"fd": "対象のファイル記述子"},
//   "戻り値": {"ok": "設定に成功したら true"},
//   "副作用": "fd の状態フラグを変更する"
// }
bool set_nonblocking(int fd) {
    const int flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

// {
//   "責務": {"close_if_open": "fd が有効なら閉じ、無効値にする"},
//   "処理": ["fd が 0 以上なら close し、-1 にする"],
//   "引数": {"fd": "閉じる記述子への参照"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "fd を閉じ、-1 を入れる"
// }
void close_if_open(int& fd) {
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
}

// {
//   "責務": {"write_all": "要求の文字列を pipe へ期限までに全部書き込む"},
//   "処理": ["非ブロッキングの fd を poll で待ちながら部分書き込みを繰り返す。期限を過ぎたら失敗とする"],
//   "引数": {
//     "fd": "書き込み先の非ブロッキング pipe",
//     "data": "書き込む文字列",
//     "deadline_ms": "単調時計での期限（ミリ秒）"
//   },
//   "戻り値": {"ok": "期限内に全部書けたら true"},
//   "副作用": "pipe へ書き込む"
// }
bool write_all(int fd, std::string_view data, std::int64_t deadline_ms) {
    std::size_t done = 0;
    while (done < data.size()) {
        const std::int64_t remaining = deadline_ms - now_steady_ms();
        if (remaining <= 0) {
            return false;
        }
        struct pollfd pfd {};
        pfd.fd = fd;
        pfd.events = POLLOUT;
        const int ready = poll(&pfd, 1, static_cast<int>(remaining));
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (ready == 0) {
            continue;
        }
        const ssize_t n = write(fd, data.data() + done, data.size() - done);
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN) {
                continue;
            }
            return false;
        }
        done += static_cast<std::size_t>(n);
    }
    return true;
}

// {
//   "責務": {"kill_and_reap": "子プロセスを SIGKILL で止めて回収する"},
//   "処理": ["SIGKILL を送り、waitpid で終了を待つ"],
//   "引数": {"pid": "子プロセスの pid"},
//   "戻り値": {"なし": "戻り値はない"},
//   "副作用": "子プロセスを終了させ、ゾンビにしないよう回収する"
// }
void kill_and_reap(pid_t pid) {
    kill(pid, SIGKILL);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
}

} // namespace

// {
//   "責務": {"build_choose_move_request": "choose_move 要求の1行 JSON を組み立てる"},
//   "処理": ["observation_json の改行と完全性を確かめ、固定の形式で連結する"],
//   "引数": {"id": "要求の識別子", "observation_json": "観測の JSON オブジェクト", "error": "理由の出力先"},
//   "戻り値": {"request": "要求の1行。失敗時は nullopt"},
//   "副作用": "error を書き換える場合がある"
// }
std::optional<std::string> build_choose_move_request(std::int64_t id,
                                                     std::string_view observation_json,
                                                     std::string* error) {
    if (has_newline(observation_json)) {
        set_error(error, "observation に改行が含まれています");
        return std::nullopt;
    }
    std::size_t pos = 0;
    skip_ws(observation_json, pos);
    if (pos >= observation_json.size() || observation_json[pos] != '{') {
        set_error(error, "observation が JSON オブジェクトではありません");
        return std::nullopt;
    }
    if (!skip_value(observation_json, pos, 1, error)) {
        return std::nullopt;
    }
    skip_ws(observation_json, pos);
    if (pos != observation_json.size()) {
        set_error(error, "observation の後に余分な文字があります");
        return std::nullopt;
    }
    std::string request = "{\"id\":";
    request += std::to_string(id);
    request += ",\"type\":\"choose_move\",\"observation\":";
    request += observation_json;
    request += "}";
    set_error(error, "");
    return request;
}

// {
//   "責務": {"parse_ai_response": "外部 AI の応答1行を解析し、要求の id と照合する"},
//   "処理": [
//     "改行を含む行と、オブジェクトとして読めない行を拒否する",
//     "id が整数であることを確かめ、expected_id と違えば捨てる",
//     "resign と move を確かめ、着手または投了として返す"
//   ],
//   "引数": {"line": "応答の1行", "expected_id": "照合する id", "error": "拒否理由の出力先"},
//   "戻り値": {"response": "解析に成功した応答。拒否時は nullopt"},
//   "副作用": "error を書き換える場合がある"
// }
std::optional<AiResponse> parse_ai_response(std::string_view line,
                                            std::int64_t expected_id,
                                            std::string* error) {
    if (has_newline(line)) {
        set_error(error, "応答に改行が含まれています");
        return std::nullopt;
    }
    std::vector<ObjectMember> members;
    if (!parse_object_members(line, members, error)) {
        return std::nullopt;
    }
    const ObjectMember* id_member = find_member(members, "id");
    if (id_member == nullptr) {
        set_error(error, "id がありません");
        return std::nullopt;
    }
    std::int64_t id = 0;
    if (!parse_int64(id_member->value, id)) {
        set_error(error, "id が整数ではありません");
        return std::nullopt;
    }
    if (id != expected_id) {
        set_error(error, "id が要求と一致しないため捨てました");
        return std::nullopt;
    }

    const ObjectMember* resign_member = find_member(members, "resign");
    const ObjectMember* move_member = find_member(members, "move");
    const bool resign_true = resign_member != nullptr && resign_member->value == "true";
    const bool has_move = move_member != nullptr;

    if (resign_true && has_move) {
        set_error(error, "resign と move が同時にあります");
        return std::nullopt;
    }
    if (resign_true) {
        AiResponse response;
        response.resign = true;
        set_error(error, "");
        return response;
    }
    if (!has_move) {
        set_error(error, "move も resign:true もありません");
        return std::nullopt;
    }
    std::string move_text;
    std::size_t pos = 0;
    if (!parse_string_token(move_member->value, pos, &move_text, error)) {
        return std::nullopt;
    }
    if (pos != move_member->value.size()) {
        set_error(error, "move の後に余分な文字があります");
        return std::nullopt;
    }
    AiResponse response;
    if (!parse_move_text(move_text, response.from, response.to)) {
        set_error(error, "move の形式が x,y,z-x,y,z ではありません");
        return std::nullopt;
    }
    set_error(error, "");
    return response;
}

// {
//   "責務": {"validate_sandbox_limits": "sandbox の上限が起動に使える値かを確かめる"},
//   "処理": [
//     "cpu_seconds が 0 なら拒否する（exec 直後に SIGXCPU で止まるため）",
//     "address_space_bytes が 0 なら拒否する"
//   ],
//   "引数": {
//     "limits": "検査する上限",
//     "error": "拒否した理由を入れる出力先。nullptr 可（成功時は空文字にする）"
//   },
//   "戻り値": {"valid": "上限が使えるなら true、拒否するなら false"},
//   "エラー": "例外は投げず、拒否は false と error で返す",
//   "副作用": "error が nullptr でなければ、その文字列を書き換える"
// }
bool validate_sandbox_limits(const AiSandboxLimits& limits, std::string* error) {
    if (limits.cpu_seconds == 0) {
        set_error(error, "sandbox の CPU 時間の上限は 1 秒以上にしてください");
        return false;
    }
    if (limits.address_space_bytes == 0) {
        set_error(error, "sandbox のアドレス空間の上限は 1 バイト以上にしてください");
        return false;
    }
    set_error(error, "");
    return true;
}

// {
//   "責務": {"build_child_environment": "子プロセスへ渡す環境変数の一覧を組み立てる"},
//   "処理": [
//     "親の環境変数は読まず、PATH=<limits.path> の1件だけを作る",
//     "exec に渡せるように、文字列の並びを返す"
//   ],
//   "引数": {"limits": "環境変数の値を持つ上限の構造体"},
//   "戻り値": {"env": "\"NAME=value\" 形式の環境変数の一覧。親の環境は含まない"},
//   "副作用": "なし（プロセスを起動しない純粋な関数）"
// }
std::vector<std::string> build_child_environment(const AiSandboxLimits& limits) {
    std::vector<std::string> env;
    env.push_back("PATH=" + limits.path);
    return env;
}

// {
//   "責務": {"run_ai_process": "外部 AI を1回起動し、要求1行を渡して応答1行を得る"},
//   "処理": [
//     "program が絶対パスか、sandbox の上限が有効かを確かめ、標準入出力の pipe と exec 失敗報告用の pipe を作る",
//     "fork し、子では標準入出力を pipe へ繋ぎ、setrlimit で上限を設定し、deny_network が true なら unshare(CLONE_NEWNET) でネットワークを禁止してから execve する（失敗は段階と errno を親へ報告して終了する）",
//     "親は要求1行を書き込んで入力を閉じ、期限まで標準出力を読む",
//     "期限超過または上限超過なら SIGKILL で止めて回収し、結果の区分を返す",
//     "標準出力の最初の1行を line に入れる"
//   ],
//   "引数": {"spec": "起動条件", "request_line": "渡す要求の1行"},
//   "戻り値": {"result": "実行結果の区分・応答行・失敗理由"},
//   "エラー": "失敗は区分と error で返し、例外は投げない",
//   "副作用": "子プロセスを起動して回収する。SIGPIPE の設定は呼び出しの前後で元に戻す",
//   "補足": "環境変数は sandbox.path による PATH のみ。ネットワークは sandbox.deny_network が true のとき unshare で禁止し、失敗は起動失敗として返す"
// }
AiProcessResult run_ai_process(const AiProcessSpec& spec, std::string_view request_line) {
    AiProcessResult result;
    if (spec.program.empty() || spec.program[0] != '/') {
        result.status = AiProcessStatus::SpawnFailed;
        result.error = "実行ファイルは絶対パスで指定してください";
        return result;
    }
    std::string limit_error;
    if (!validate_sandbox_limits(spec.sandbox, &limit_error)) {
        result.status = AiProcessStatus::SpawnFailed;
        result.error = limit_error;
        return result;
    }
    if (has_newline(request_line)) {
        result.status = AiProcessStatus::IoError;
        result.error = "要求に改行が含まれています";
        return result;
    }

    int in_pipe[2] = {-1, -1};
    int out_pipe[2] = {-1, -1};
    int err_pipe[2] = {-1, -1};
    auto cleanup_pipes = [&]() {
        for (int* p : {in_pipe, out_pipe, err_pipe}) {
            close_if_open(p[0]);
            close_if_open(p[1]);
        }
    };
    if (pipe(in_pipe) != 0 || pipe(out_pipe) != 0 || pipe(err_pipe) != 0) {
        cleanup_pipes();
        result.status = AiProcessStatus::SpawnFailed;
        result.error = "pipe の作成に失敗しました";
        return result;
    }
    // 子へ残すのは dup2 で繋ぐ標準入出力だけにする。他の端は exec で閉じる。
    for (int* p : {in_pipe, out_pipe, err_pipe}) {
        fcntl(p[0], F_SETFD, FD_CLOEXEC);
        fcntl(p[1], F_SETFD, FD_CLOEXEC);
    }

    // argv は program と引数。環境変数は親の環境を引き継がず、sandbox の PATH だけを渡す。
    std::vector<std::string> argv_store;
    argv_store.push_back(spec.program);
    for (const std::string& a : spec.args) {
        argv_store.push_back(a);
    }
    std::vector<char*> argv;
    for (std::string& a : argv_store) {
        argv.push_back(a.data());
    }
    argv.push_back(nullptr);
    std::vector<std::string> env_store = build_child_environment(spec.sandbox);
    std::vector<char*> envp;
    for (std::string& e : env_store) {
        envp.push_back(e.data());
    }
    envp.push_back(nullptr);

    // 子で使う上限は fork の前に作る。子では確保を避けるため、既存の値を渡すだけにする。
    const rlimit cpu_limit{static_cast<rlim_t>(spec.sandbox.cpu_seconds),
                           static_cast<rlim_t>(spec.sandbox.cpu_seconds)};
    const rlimit as_limit{static_cast<rlim_t>(spec.sandbox.address_space_bytes),
                          static_cast<rlim_t>(spec.sandbox.address_space_bytes)};

    // 子プロセスへ渡す前に fork する。子は pipe の端を繋いで exec する。
    const pid_t pid = fork();
    if (pid < 0) {
        cleanup_pipes();
        result.status = AiProcessStatus::SpawnFailed;
        result.error = "fork に失敗しました";
        return result;
    }
    if (pid == 0) {
        dup2(in_pipe[0], STDIN_FILENO);
        dup2(out_pipe[1], STDOUT_FILENO);
        // 上限を設定してから、ネットワークを禁止して exec する。どこかで失敗したら exec せず、段階と errno を親へ知らせて終了する。
        if (setrlimit(RLIMIT_CPU, &cpu_limit) != 0 || setrlimit(RLIMIT_AS, &as_limit) != 0) {
            const ChildFailure failure{kChildStageRlimit, errno};
            ssize_t ignored_limit = write(err_pipe[1], &failure, sizeof(failure));
            (void)ignored_limit;
            _exit(127);
        }
        // 既定でネットワークを禁止する。unshare に失敗したら、黙って通さず起動失敗として親へ返す。
        if (spec.sandbox.deny_network && unshare(CLONE_NEWNET) != 0) {
            const ChildFailure failure{kChildStageUnshare, errno};
            ssize_t ignored_unshare = write(err_pipe[1], &failure, sizeof(failure));
            (void)ignored_unshare;
            _exit(127);
        }
        execve(spec.program.c_str(), argv.data(), envp.data());
        // exec に失敗したら段階と errno を親へ知らせて終了する。
        const ChildFailure failure{kChildStageExec, errno};
        ssize_t ignored = write(err_pipe[1], &failure, sizeof(failure));
        (void)ignored;
        _exit(127);
    }

    // 親は子側の端を閉じ、親側の端だけを使う。
    close_if_open(in_pipe[0]);
    close_if_open(out_pipe[1]);
    close_if_open(err_pipe[1]);

    // 子が先に終了して pipe が壊れても親が落ちないよう、書き込み中だけ SIGPIPE を無視する。
    struct sigaction ignore_action {};
    struct sigaction old_action {};
    ignore_action.sa_handler = SIG_IGN;
    sigaction(SIGPIPE, &ignore_action, &old_action);

    const std::int64_t deadline = now_steady_ms() + spec.timeout_ms;
    std::string request(request_line);
    request.push_back('\n');
    const bool wrote = set_nonblocking(in_pipe[1]) && write_all(in_pipe[1], request, deadline);
    close_if_open(in_pipe[1]);
    sigaction(SIGPIPE, &old_action, nullptr);

    // exec 前に失敗していれば、子は段階と errno を書いて終了している。
    ChildFailure child_failure{};
    const ssize_t got_failure = read(err_pipe[0], &child_failure, sizeof(child_failure));
    close_if_open(err_pipe[0]);
    if (got_failure > 0) {
        int status = 0;
        waitpid(pid, &status, 0);
        close_if_open(out_pipe[0]);
        result.status = AiProcessStatus::SpawnFailed;
        const char* prefix = "exec に失敗しました: ";
        if (child_failure.stage == kChildStageRlimit) {
            prefix = "資源の上限の設定に失敗しました: ";
        } else if (child_failure.stage == kChildStageUnshare) {
            prefix = "ネットワークの禁止（unshare）に失敗しました: ";
        }
        result.error = std::string(prefix) + std::strerror(child_failure.err);
        return result;
    }
    if (!wrote) {
        kill_and_reap(pid);
        close_if_open(out_pipe[0]);
        if (now_steady_ms() >= deadline) {
            result.status = AiProcessStatus::Timeout;
            result.error = "要求の書き込み中に期限を超えたため停止しました";
        } else {
            result.status = AiProcessStatus::IoError;
            result.error = "要求の書き込みに失敗しました";
        }
        return result;
    }

    // 標準出力を期限まで読む。改行を見つけた時点で最初の1行は確定する。
    if (!set_nonblocking(out_pipe[0])) {
        kill_and_reap(pid);
        close_if_open(out_pipe[0]);
        result.status = AiProcessStatus::IoError;
        result.error = "標準出力の設定に失敗しました";
        return result;
    }
    std::string output;
    bool eof = false;
    while (!eof) {
        const std::int64_t remaining = deadline - now_steady_ms();
        if (remaining <= 0) {
            kill_and_reap(pid);
            close_if_open(out_pipe[0]);
            result.status = AiProcessStatus::Timeout;
            result.error = "期限を超えたため停止しました";
            return result;
        }
        struct pollfd pfd {};
        pfd.fd = out_pipe[0];
        pfd.events = POLLIN;
        const int ready = poll(&pfd, 1, static_cast<int>(remaining));
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            kill_and_reap(pid);
            close_if_open(out_pipe[0]);
            result.status = AiProcessStatus::IoError;
            result.error = "poll に失敗しました";
            return result;
        }
        if (ready == 0) {
            continue;
        }
        char buffer[4096];
        const ssize_t n = read(out_pipe[0], buffer, sizeof(buffer));
        if (n < 0) {
            if (errno == EAGAIN || errno == EINTR) {
                continue;
            }
            kill_and_reap(pid);
            close_if_open(out_pipe[0]);
            result.status = AiProcessStatus::IoError;
            result.error = "標準出力の読み出しに失敗しました";
            return result;
        }
        if (n == 0) {
            eof = true;
            break;
        }
        output.append(buffer, static_cast<std::size_t>(n));
        if (output.size() > spec.max_output_bytes) {
            kill_and_reap(pid);
            close_if_open(out_pipe[0]);
            result.status = AiProcessStatus::OutputTooLarge;
            result.error = "標準出力が上限を超えたため停止しました";
            return result;
        }
        if (output.find('\n') != std::string::npos) {
            break;
        }
    }
    close_if_open(out_pipe[0]);
    if (output.empty()) {
        kill_and_reap(pid);
        result.status = AiProcessStatus::IoError;
        result.error = "応答がありませんでした";
        return result;
    }

    // 応答行は得ているので Ok とする。子の終了は期限まで待ち、過ぎたら kill して回収する。
    while (true) {
        int status = 0;
        const pid_t done = waitpid(pid, &status, WNOHANG);
        if (done == pid || done < 0) {
            break;
        }
        if (now_steady_ms() >= deadline) {
            kill_and_reap(pid);
            break;
        }
        struct timespec nap {0, 1000000};
        nanosleep(&nap, nullptr);
    }

    const std::size_t newline = output.find('\n');
    std::string line = (newline == std::string::npos) ? output : output.substr(0, newline);
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    result.status = AiProcessStatus::Ok;
    result.line = std::move(line);
    return result;
}

} // namespace kadoka::shogi3d
