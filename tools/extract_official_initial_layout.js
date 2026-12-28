#!/usr/bin/env node
// 公式サイトの公開JSから初期配置の関数 Br を切り出して実行し、1駒1行の TSV を標準出力へ書きます。
// ネットワークには接続せず、入力ファイルを読むだけです。
// 使い方: node tools/extract_official_initial_layout.js <公開JSのパス> > initial_position_official.tsv

'use strict';

const fs = require('fs');
const vm = require('vm');

// {
//   "責務": {"SPECIES_BY_CODE": "公式の駒コードを英語の駒種名と日本語の名称へ対応づける表"},
//   "処理": ["駒コードごとに、英語の駒種名、公式の name、公式の shortname を持つ"],
//   "補足": {"根拠": "入力ファイル内の定義を verifyDefinitions で照合してから使う"}
// }
const SPECIES_BY_CODE = {
    aa: { species: 'Pawn', name: '歩兵', shortname: '歩' },
    ab: { species: 'Lance', name: '香車', shortname: '香' },
    ac: { species: 'Knight', name: '桂馬', shortname: '桂' },
    ad: { species: 'Silver', name: '銀将', shortname: '銀' },
    ae: { species: 'Gold', name: '金将', shortname: '金' },
    af: { species: 'Bishop', name: '角行', shortname: '角' },
    ag: { species: 'Rook', name: '飛車', shortname: '飛' },
    ah: { species: 'King', name: '王将', shortname: '玉' },
};

// 期待する件数です。
const EXPECTED_TOTAL = 372;
const EXPECTED_PER_SIDE = 186;

// {
//   "責務": {"extractBrBody": "入力文字列から初期配置の関数 Br の本体を切り出す"},
//   "処理": [
//     "`function Br(){` の位置を探し、見つからなければエラーにする",
//     "その位置から `var Vr=` の直前までを本体として返す",
//     "`var Vr=` が見つからなければエラーにする"
//   ],
//   "引数": {"src": "公式の公開JSの全文"},
//   "戻り値": {"body": "関数 Br の宣言から末尾までの文字列"},
//   "エラー": {"未検出": "`function Br(){` または `var Vr=` が無い場合は例外を投げる"}
// }
function extractBrBody(src) {
    const start = src.indexOf('function Br(){');
    if (start < 0) {
        throw new Error('入力ファイルに function Br(){ が見つかりません');
    }
    const end = src.indexOf('var Vr=', start);
    if (end < 0) {
        throw new Error('入力ファイルに var Vr= が見つかりません');
    }
    return src.slice(start, end);
}

// {
//   "責務": {"verifyEnum": "手番の列挙 S の定義が入力ファイルにあることを確認する"},
//   "処理": [
//     "`e[e.BLACK=0]` と `e[e.WHITE=1]` の定義があるかを確認する",
//     "無ければエラーにする",
//     "確認できたら文脈として使う { BLACK: 0, WHITE: 1 } を返す"
//   ],
//   "引数": {"src": "公式の公開JSの全文"},
//   "戻り値": {"S": "手番の列挙 { BLACK: 0, WHITE: 1 }"},
//   "エラー": {"未検出": "定義が見つからない場合は例外を投げる"}
// }
function verifyEnum(src) {
    if (!src.includes('e[e.BLACK=0]') || !src.includes('e[e.WHITE=1]')) {
        throw new Error('入力ファイルに手番の列挙（e[e.BLACK=0] / e[e.WHITE=1]）が見つかりません');
    }
    return { BLACK: 0, WHITE: 1 };
}

// {
//   "責務": {"verifyDefinitions": "駒コードの英語名・name・shortname が入力ファイルに定義されていることを確認する"},
//   "処理": [
//     "`species:`コード`,name:`名前`,shortname:`略称`` の形の定義を正規表現で全て読み取る",
//     "SPECIES_BY_CODE の各コードについて、name と shortname が一致する定義があるかを照合する",
//     "1つでも一致しなければエラーにする"
//   ],
//   "引数": {"src": "公式の公開JSの全文"},
//   "戻り値": {"なし": "戻り値はない"},
//   "エラー": {"不一致": "定義が見つからない駒コードがあれば例外を投げる"}
// }
function verifyDefinitions(src) {
    const pattern = /species:`(\w\w)`,name:`([^`]+)`,shortname:`([^`]+)`/g;
    const found = new Set();
    let m;
    while ((m = pattern.exec(src)) !== null) {
        found.add(`${m[1]}|${m[2]}|${m[3]}`);
    }
    for (const [code, info] of Object.entries(SPECIES_BY_CODE)) {
        const key = `${code}|${info.name}|${info.shortname}`;
        if (!found.has(key)) {
            throw new Error(`駒コード ${code} の定義（${info.name} / ${info.shortname}）が入力ファイルに見つかりません`);
        }
    }
}

// {
//   "責務": {"runBr": "切り出した関数 Br を隔離した文脈で実行し、初期配置の戻り値を得る"},
//   "処理": [
//     "Node の大域（require や process など）を持たない新しい vm 文脈を作る",
//     "文脈に手番の列挙 S だけを置き、本体の後ろで Br() を呼ぶ",
//     "戻り値を受け取る"
//   ],
//   "引数": {"body": "関数 Br の本体", "S": "手番の列挙"},
//   "戻り値": {"board": "9筋 x 81要素の配列。要素は [手番, 駒コード] または空の配列"},
//   "補足": {"隔離": "vm の文脈は Node の大域を持たないため、公式JSの本体からファイル操作などはできない"}
// }
function runBr(body, S) {
    const sandbox = { S };
    vm.createContext(sandbox);
    return vm.runInContext(`${body}\nBr();`, sandbox, { timeout: 5000 });
}

// {
//   "責務": {"toRows": "初期配置の戻り値を、1駒1行の情報の配列へ変換する"},
//   "処理": [
//     "第1添字 xi（0〜8）を x = xi+1 とする",
//     "添字 k（0〜80）を y = (k % 9)+1、z = floor(k / 9)+1 とする",
//     "空の要素は無視し、手番を White / Black、駒コードを英語の駒種名へ変換する",
//     "合計と手番ごとの件数が期待値と違えばエラーにする"
//   ],
//   "引数": {"board": "runBr の戻り値", "S": "手番の列挙"},
//   "戻り値": {"rows": "[x, y, z, owner, species] の配列"},
//   "エラー": {"件数不一致": "合計 372、白黒それぞれ 186 でなければ例外を投げる", "未知の値": "未知の手番や駒コードがあれば例外を投げる"}
// }
function toRows(board, S) {
    const rows = [];
    for (let xi = 0; xi < 9; xi++) {
        for (let k = 0; k < 81; k++) {
            const p = board[xi][k];
            if (!p || p.length === 0) {
                continue;
            }
            let owner;
            if (p[0] === S.WHITE) {
                owner = 'White';
            } else if (p[0] === S.BLACK) {
                owner = 'Black';
            } else {
                throw new Error(`未知の手番です: ${p[0]}`);
            }
            const info = SPECIES_BY_CODE[p[1]];
            if (!info) {
                throw new Error(`未知の駒コードです: ${p[1]}`);
            }
            const x = xi + 1;
            const y = (k % 9) + 1;
            const z = Math.floor(k / 9) + 1;
            rows.push([x, y, z, owner, info.species]);
        }
    }

    const whiteCount = rows.filter((r) => r[3] === 'White').length;
    const blackCount = rows.filter((r) => r[3] === 'Black').length;
    if (rows.length !== EXPECTED_TOTAL || whiteCount !== EXPECTED_PER_SIDE || blackCount !== EXPECTED_PER_SIDE) {
        throw new Error(
            `件数が期待と違います: 合計 ${rows.length}、白 ${whiteCount}、黒 ${blackCount}`
        );
    }
    return rows;
}

// {
//   "責務": {"main": "入力ファイルから初期配置を切り出し、TSV を標準出力へ書く"},
//   "処理": [
//     "第1引数のファイルを読む",
//     "関数 Br の切り出し、手番の列挙と駒定義の確認を行う",
//     "Br を実行し、1駒1行の TSV（ヘッダ付き）を標準出力へ書く"
//   ],
//   "引数": {"argv[2]": "公式の公開JSのファイルパス"},
//   "戻り値": {"code": "成功なら 0、失敗なら 1"},
//   "副作用": {"標準出力": "TSV を書く", "標準エラー": "失敗時にエラーを書く"}
// }
function main() {
    const inputPath = process.argv[2];
    if (!inputPath) {
        process.stderr.write('使い方: node tools/extract_official_initial_layout.js <公開JSのパス>\n');
        return 1;
    }

    const src = fs.readFileSync(inputPath, 'utf8');
    const body = extractBrBody(src);
    const S = verifyEnum(src);
    verifyDefinitions(src);

    const board = runBr(body, S);
    const rows = toRows(board, S);

    const lines = ['x\ty\tz\towner\tspecies'];
    for (const r of rows) {
        lines.push(r.join('\t'));
    }
    process.stdout.write(lines.join('\n') + '\n');
    return 0;
}

try {
    process.exitCode = main();
} catch (err) {
    process.stderr.write(`エラー: ${err.message}\n`);
    process.exitCode = 1;
}
