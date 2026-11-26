# 基本設計書 v0.1 — HokutoConvert

- 対象リポジトリ: `BWDSF3104/hokuto-convert`
- 対象作品: PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』
- 文書状態: **基本設計案（調査継続中・方式未確定）**
- 基準日: 2026-11-26
- 上位文書: `docs/PROJECT_SPEC.md`（ユーザー提示の要求仕様・正典）
- 調査根拠: `docs/RESEARCH_RESULTS.md`、`docs/ARCHITECTURE.md`、`docs/RECOMPATIBILITY.md`、`docs/ai/`

> 本書は既存の要求仕様・調査結果を実装可能な構成へ整理する基本設計である。調査で未検証の事項を確定仕様へ格上げしない。方式Bを暫定主軸とするが、Phase 05 の最終方式決定およびユーザーの実装開始指示を代替しない。Phase 06 以降の実装を本書だけで開始してはならない。

---

## 1. 目的と設計方針

### 1.1 目的

PS2版の対戦部分を Windows 10/11 x64 のネイティブアプリとして再現し、原作のゲーム進行・対戦挙動を維持したまま高解像度表示とロールバック方式のオンライン対戦を提供する。

最終成果物は PCSX2 および PS2 BIOS に依存せず単体起動するアプリケーションとする。PCSX2 は開発時の原作挙動観測・比較環境であり、製品実行基盤にはしない。

### 1.2 設計原則

1. 原作との一致を優先し、未解析のゲーム仕様を推測値で埋めない。
2. シミュレーションと描画・音声・ネットワーク等の外部副作用を分離する。
3. すべての対戦状態をフレーム境界で再現・保存・復元できる構造にする。
4. 表示解像度・高画質素材の変更でゲーム座標、判定、フレーム進行を変えない。
5. 既存OSSを優先評価し、独自実装は不足部分に限定する。
6. 調査で確認した事実、仮説、未検証事項、設計上の決定を区別する。
7. 原作ISO・BIOS・抽出素材・再コンパイル生成コードをGit管理対象に含めない。
8. Phase 06 以降の実装はユーザーの明示的な開始指示後に行う。

### 1.3 対象範囲

**対象**
- 対戦モードのゲーム進行・キャラクター・技・判定・ゲージ等
- オフライン対戦
- 全プレイアブルキャラクターへの段階的対応
- 高解像度レンダリングとオフライン素材高画質化
- コントローラー入力
- ロールバックオンライン対戦
- 対戦検証用ツール、ログ、リプレイ（実装優先度は後述）

**対象外**
- ヒストリーモード、サバイバル、DVD特典
- PS2 BIOS の配布・同梱
- 製品版でのPS2エミュレーター実行
- 権利確認のない原作データ・派生物の公開配布

---

## 2. 現状認識と設計上の前提

### 2.1 確認済み事項

- ユーザー提供ISOは `docs/ai/reference/external-input-paths.md` 記載のSHA-1/MD5/CRC-32/セクタ数がredump公称値と一致。
- ELFは `/SLPM_666.60`、ELF32 little-endian MIPS EXEC、entry `0x00100008`。PS2Recompで5,582関数を抽出。
- PS2RecompのL1 decode failures 0を確認。解析設定により8関数を除外した構成でUnhandled instructions 0。ただしindirect control-flow warningは残る。
- PS2RecompのMSVC互換実験パッチで `ps2x_tests` 523/523合格。
- `ps2EntryRunner` はELF entry実行、IOP module.pak読み込み、GS初期化、ゲームデータ検索、tick 130までのframe uploadに到達。
- 現在のL3停止原因はEE main threadとGS async callbackのstack領域重複が有力。run22の保存RA破損ログがあるが、callback invocationからの直接ログ等、最終確認は残る。
- ISO内の `FARC`、nested FARC、`PALH`、`TEXH`、`VAGp`、`SDRV`、`SMLT`、`GIBM` 系データを確認。全フィールド意味・完全抽出仕様は未確定。
- GGPOが要求する完全決定論、状態保存・復元、描画なし1フレームstepの必要性を整理済み。対象ゲームでの達成は未検証。

### 2.2 未確定・未達事項

- PS2Recomp経路で対戦画面まで到達し、対戦1試合を完走できるか。
- PS2Recompの間接分岐、syscall、EE/IOP/VU/GS/DMA挙動の対象ゲーム適合性。
- GS置換層の必要機能・描画負荷・性能。
- PCSX2と同じ初期状態・入力列でのフレーム単位一致。
- 対戦ロジックの状態変数・状態遷移・技データの完全な把握。
- 全アセットの抽出、TEXHデコード、VAGp境界規則、GIBM形式、素材ID対応表。
- runtime全体（EE/IOP/DMA/GS/VU/タイマー等）の完全な状態保存・復元。
- GGPO統合後のdesyncゼロ、遅延・パケットロス環境での品質。
- 最終描画API、AI高画質化モデル、オンラインマッチング/リレー構成。

### 2.3 記録間の不整合

現行READMEには「ISOパス未受領」「R002等ブロック中」と記載がある一方、`external-input-paths.md` と `RESEARCH_RESULTS.md` は2026-11-26にISO受領・ハッシュ一致・ISO/ELF実測済みと記載している。本設計では後者の実測記録を根拠として扱い、READMEの進捗表示は別途更新対象とする。進捗管理の正本はMemory Bankと実測報告を照合して維持する。

---

## 3. システム全体構成

### 3.1 論理構成

```text
┌────────────────────────────────────────────────────────────┐
│ Windows Application                                        │
│                                                            │
│  Frontend / Platform                                       │
│  ├─ Window & lifecycle                                     │
│  ├─ Controller input (SDL3 candidate)                      │
│  ├─ Audio output (SDL3 Audio candidate)                    │
│  ├─ Renderer (D3D11 candidate; API not finalized)           │
│  └─ UI / settings / diagnostics                            │
│                  │                                         │
│  Presentation boundary                                     │
│  ├─ GS command interpretation / render backend             │
│  ├─ Texture & palette resources                            │
│  ├─ Audio event playback                                    │
│  └─ Visual effects / frame presentation                     │
│                  ▲                                         │
│  Simulation boundary (fixed 60 Hz, deterministic)           │
│  ├─ Frame scheduler                                         │
│  ├─ Recompiled guest program (provisional route B)          │
│  ├─ EE CPU context + guest memory                           │
│  ├─ IOP / DMA / SIF / VU / GS state adapters as required    │
│  ├─ syscall and hardware service dispatch                  │
│  ├─ deterministic RNG and timers                            │
│  └─ state serialize / restore / hash                        │
│                  ▲                                         │
│  Rollback / session layer (GGPO candidate)                  │
│  ├─ local input capture and frame assignment                │
│  ├─ prediction / rollback / resimulation                    │
│  ├─ synchronization and desync diagnostics                  │
│  └─ transport adapter (UDP/P2P; relay if required)          │
│                                                            │
│  Data / asset layer                                         │
│  ├─ original extracted assets (external, not committed)    │
│  ├─ processed high-resolution variants                     │
│  ├─ asset manifest and provenance                           │
│  └─ verified gameplay data / reference captures             │
└────────────────────────────────────────────────────────────┘

Development-only:
  ISO analyzer / ELF analyzer / Ghidra / PCSX2 debugger bridge
  differential frame tester / asset inspection / report generator
```

### 3.2 実行モード

| モード | 用途 | シミュレーション |
|---|---|---|
| Offline | ローカル対戦・動作確認 | 60 Hz fixed-step |
| Headless | 決定論性・回帰テスト | 描画/音声なしでstep |
| Rollback local | 同一PC内2プロセス対戦 | GGPO相当の入力予測・復元 |
| Online | 別PC間対戦 | GGPO＋transport |
| Reference | PCSX2との原作比較 | 開発専用。製品に含めない |

---

## 4. モジュール設計

### 4.1 Platform / Frontend

責務:
- Windowsアプリの起動・終了・ウィンドウ・設定
- コントローラー列挙、接続/切断、再割当て
- 表示解像度・フルスクリーン・垂直同期等の表示設定
- ログ・診断情報・ユーザー操作UI

制約:
- OSイベントや入力ポーリング時刻をゲームフレームへ直接混入させない。
- 入力はフレーム番号に割り当ててからSimulationへ渡す。
- UIアニメーションやウィンドウ状態はrollback対象に含めない。

### 4.2 Input

初期論理入力:
- 方向: 上下左右（斜めは方向ビットの組み合わせ）
- ボタン: 弱P / 強P / 弱K / 強K / ブースト（A/B/C/D/E相当）
- 必要に応じてStart/Select等のメニュー入力を分離

設計:
- SDL3を候補とし、物理デバイス入力をゲーム固有の論理入力ビット列へ変換する。
- ボタン配置はユーザー変更可能とする。
- 対戦中の入力表現は固定長・決定論的な形式とする。
- 入力サンプルはframe numberと紐付け、rollback再実行時は同じ入力列を供給する。
- キーボードは開発・予備操作用として扱い、コントローラーを主要入力とする。

未確定:
- 原作の同時押し、入力優先順位、先行入力受付、方向保持、入力バッファの詳細はPCSX2実測で確定する。

### 4.3 Simulation / Guest Runtime

責務:
- 固定60Hzの1フレーム進行
- 再コンパイル済みguest codeの実行（方式B採用時）
- guest memory、CPU context、syscall、スレッド・割り込み等の管理
- PS2ハードウェア依存機能のサービス提供
- 決定論的な乱数・タイマー
- 状態保存・復元・ハッシュ

設計上の必須条件:
- `step(frame_input)` は描画・音声・ネットワークI/Oを実行せず、ゲーム状態だけを次フレームへ進める。
- 同じstateとinputから同じnext stateを生成する。
- 実時間時計、OSスレッド競合、未固定乱数、非決定論的なコンテナ順序をゲーム状態へ持ち込まない。
- guest側でゲーム進行に影響する全メモリ・CPU・デバイス状態を把握する。
- 状態保存の対象範囲は実測に基づき確定し、guest RAMだけで完全と仮定しない。

方式Bの暫定対象:
- PS2Recomp生成C++と対応runtime
- EE CPU context / guest memory
- syscall dispatch
- IOP、DMA、SIF、VU、GS等のうちゲーム進行に影響する状態
- guest newlib互換RNG状態
- EE scheduler、callback、割り込み、タイマー状態

### 4.4 PS2 Hardware Compatibility Layer

責務:
- ゲームが利用するPS2サービス・デバイス動作をWindows上で代替する。
- guest側が期待するレジスタ・メモリ・イベント・完了通知の意味論を保つ。
- GS出力を描画コマンド/リソースへ変換し、音声をpresentation側へイベント化する。

設計方針:
- API名だけを模倣せず、引数・戻り値・副作用・タイミングを確認する。
- 未実装機能を成功扱いするstubを残さない。未対応時は診断可能なエラーとする。
- 原作で不要と実証できた機能のみ省略する。
- 各サービスに単体テストとPCSX2比較ログを設ける。

### 4.5 Rendering / GS replacement

責務:
- GS command / framebuffer / texture / palette等の描画データを解釈する。
- 原作の画面構成・描画順序・ブレンド・アルファ・スプライト配置を再現する。
- 640×448基準の原作座標系から表示解像度へ変換する。
- 高解像度素材と原作素材をmanifestに従い選択する。

暫定API候補:
- Direct3D 11。最終決定ではない。PS2Recomp runtimeとの統合、GS表現、必要な拡張、性能、保守性を比較して確定する。

解像度:
- 内部論理座標: 640×448を基準候補として固定。
- 表示: 1920×1080を基準、2560×1440および3840×2160を拡張目標。
- 640×480p改造は可視領域変更として扱い、内部ゲーム座標・当たり判定と混同しない。
- アスペクト比、クロップ、画面端の見切れを原作と比較する。

### 4.6 Audio

責務:
- guest側の音声処理を必要な範囲で代替する。
- simulationから音声イベントを受け、presentation側で再生する。
- rollback再実行時に同じSE/BGMを重複再生しないよう、イベントID・frame番号で抑制/取消しを行う。

候補:
- SDL3 Audio。SPU2等の完全互換が必要か、ゲームが使用する機能範囲を実測して決定する。
- VAGpの完全なコンテナ規則・サンプル境界を確定してから音声抽出パイプラインを実装する。

### 4.7 Asset Pipeline

責務:
- ISO内アーカイブの解析・抽出
- PALH/TEXH等のデコード
- アニメーション/素材ID/キャラクター/ステージの対応付け
- AI高画質化、検査、原作素材への切り戻し
- manifest生成と素材の由来・変換条件の記録

原則:
- 元素材はimmutableな外部入力として扱う。
- 変換素材は元素材と1対1または明示的な多対1/1対多対応を持つ。
- ファイル名だけでなく、ハッシュ・内部ID・寸法・パレット・フレーム順を記録する。
- AI補完はオフラインで実行し、ゲーム中の推論は行わない。
- AI生成素材の形状変化、文字化け、色変化、フレーム間ちらつきを検査する。
- 失敗時はmanifest上で原作素材へ即時切り替えられるようにする。

### 4.8 Rollback / Network

責務:
- local inputをframe単位で収集・送信する。
- 相手入力の未着フレームを予測する。
- 遅延入力受信時に保存済みstateへ戻り、正しい入力列で再実行する。
- desync検出、接続状態、遅延統計を記録する。

候補:
- GGPO（MIT）を第一候補とする。
- UDP/P2Pを基本候補とし、NAT越え不能等の場合はrelayを検討する。
- transport、matchmaking、relayはrollback coreと分離する。

ネットワークで同期するもの:
- session/game version、キャラクター選択等の対戦初期条件
- frame番号付き論理入力
- 必要な同期/診断メタデータ

ネットワークで毎フレーム送らないもの:
- 画像、音声波形、描画コマンド、全ゲーム状態（通常のrollback入力同期では不要）
- 状態ハッシュは診断・desync検出用途として定期送信を検討する。

### 4.9 Development / Reference Tools

- ISO/ELF analyzer: ディスク・ELF・コード・アセット索引の再現可能な解析
- PCSX2 bridge: Debugger等で観測可能な情報を収集。PCSX2-MCP既存実装を先に評価する
- Frame capture: 同一フレームの画像・入力・メモリ観測記録
- Differential tester: PCSX2基準とnative runtimeの入力・状態・画像を比較
- Asset viewer: palette/texture/frameを可視化し、解析誤りを検出
- Report generator: 調査結果と未確定事項を日本語で出力

これらは開発支援であり、製品の実行依存にしない。

---

## 5. データ設計

### 5.1 ゲーム状態

状態構造は解析後に確定する。基本的な論理分類は次のとおり。

| 分類 | 例 | rollback保存 |
|---|---|---|
| Guest CPU | PC、GPR、HI/LO、COP0/COP1、VU状態 | 対象経路で必要な全状態 |
| Guest memory | RDRAM、scratchpad、ゲーム進行に関係するメモリ | 必須 |
| Scheduler | thread、callback、interrupt、timer、queue | ゲーム進行に影響するものは必須 |
| IOP/DMA/SIF | IOP RAM/CPU、DMA channel、transfer状態 | 影響範囲を実測して決定 |
| GS/VU | command/transfer/pipeline状態 | ゲーム進行に影響する状態は保存。描画専用cacheは除外可能 |
| RNG | seedだけでなく現在の内部状態 | 必須 |
| Presentation | 再生済みSE、表示済みエフェクト等 | 原則として演出イベント/取消し情報のみ |
| Host/UI | ウィンドウ、メニュー、デバイス名 | 対象外 |

**重要:** 上表は分類方針であり、実際に必要なメモリ範囲・デバイス状態を確定した一覧ではない。

### 5.2 SaveState / LoadState / Hash

論理インターフェース案:

```cpp
struct FrameInput {
    std::uint32_t buttons;
    std::int8_t axis_x;
    std::int8_t axis_y;
};

struct StateBlob; // versioned, deterministic serialization

class IDeterministicSimulation {
public:
    virtual void step(const FrameInput* inputs, std::size_t count) = 0;
    virtual StateBlob save_state() const = 0;
    virtual void load_state(const StateBlob& state) = 0;
    virtual std::uint64_t state_hash() const = 0;
};
```

- serializationはバージョン付きとし、padding、未初期化領域、ポインタ値、host addressを含めない。
- ハッシュ対象は将来のゲーム進行へ影響するstate。描画キャッシュ等の非ゲーム状態を混ぜない。
- SaveStateは同一ビルド・同一ゲームバージョンを前提とし、異なるバージョン間互換は別要件とする。
- state blobの圧縮は正しさの検証後に最適化する。

### 5.3 Asset Manifest案

各素材に最低限以下を記録する:
- stable asset ID
- source archive / entry / offset
- source hash
- decoded format / dimensions / palette / frame count
- animation/frame origin / duration
- processed asset path / processed hash
- processing model / version / parameters
- review status（原作一致確認済み・要確認・不採用）
- fallback original asset

### 5.4 Gameplay Database

キャラクター、技、発生/持続/硬直、キャンセル条件、攻撃判定/食らい判定、ダメージ、ゲージ変化、アニメーションID等を構造化する。根拠種別（PCSX2実測、コード解析、既存資料、仮説）と確度をフィールドまたは付帯メタデータで記録する。未解析値を既定値で補完しない。

---

## 6. 主要処理フロー

### 6.1 起動

1. 設定・ログ初期化
2. asset manifestと必要データの検証
3. renderer/audio/input初期化
4. simulation/runtime初期化
5. ゲーム初期化・タイトル/対戦選択フロー
6. 対戦開始条件を確定し、初期stateを作成
7. offlineまたはrollback sessionへ遷移

起動時にISOやBIOSを要求しない。原作ISOは開発用解析ツールだけが読む。

### 6.2 1フレーム進行

1. input layerがframe Nの論理入力を確定
2. rollback layerがframe Nに対応するlocal/remote inputを供給
3. simulationが固定60Hzの1 stepを実行
4. state hash/diagnosticsを必要な頻度で取得
5. simulationが発生させたpresentation eventを確定
6. renderer/audioが確定イベントと現在状態を表示・再生

rollbackによる再シミュレーション中は、描画・音声・OS I/Oを再実行しない。再シミュレーション後に確定したpresentation状態だけを反映する。

### 6.3 Rollback

1. remote inputが予定frameまでに届かなければ予測入力を使用
2. 過去frameの正しい入力が届き、予測と異なる場合、該当frame直前のstateをrestore
3. 正しい入力列で現在frameまでheadless再実行
4. state hashを比較し、差異があればframe・入力・state分類を記録
5. presentation eventを再構築し、重複音声・エフェクトを抑止

---

## 7. 非機能要件

| ID | 要件 | 検証方法 |
|---|---|---|
| NFR-001 | Windows 10/11 x64 | 対象OS実機起動 |
| NFR-002 | 60Hz simulation | frame scheduler計測・長時間試験 |
| NFR-003 | 解像度変更でゲーム結果不変 | 同一入力のstate hash比較 |
| NFR-004 | deterministic replay | 同一state/input列のhash一致 |
| NFR-005 | Save/Load再現性 | save→load→再実行のhash一致 |
| NFR-006 | rollback resimulation | 予測誤りを注入しdesync 0 |
| NFR-007 | rendering/audio分離 | headless実行・副作用検査 |
| NFR-008 | 原作挙動一致 | PCSX2との差分比較 |
| NFR-009 | asset fallback | 高画質素材を無効化して原作素材へ復帰 |
| NFR-010 | 原作データを配布物に混入させない | package内容監査 |

性能目標（GPU/CPU使用率、最大rollback frame数、入力遅延、ロード時間、メモリ上限）は実測可能なprototypeを得てから数値化する。現時点で根拠のない性能値を約束しない。

---

## 8. 技術選定（暫定）

| 領域 | 候補 | 現時点の扱い |
|---|---|---|
| 言語 | C++20 | PS2Recomp統合互換性を優先。C++23案は再評価 |
| Build | CMake 3.20+ / Ninja / MSVC | 暫定採用 |
| PS2再コンパイル | ran-j/PS2Recomp | 方式Bの中核候補。commit SHA固定前 |
| 静的解析 | Ghidra / Capstone | 調査用 |
| 原作基準 | PCSX2 Debugger | 開発時のみ。導入・実測待ち |
| Renderer | Direct3D 11 | 暫定候補。GS統合評価後に決定 |
| Input | SDL3 | 候補 |
| Audio | SDL3 Audio | 候補 |
| Rollback | GGPO | 第一候補。simulation適合性試験が前提 |
| Transport | UDP / P2P / relay | 詳細設計前 |
| Image tools | OpenCV + 比較対象AIモデル | Phase 07で選定 |
| Tests | GoogleTest + 専用determinism tests | 未整備 |

PS2RecompはGPL-3.0である。最終配布形態、派生物、リンク方法、依存ライセンスの適合性は実装前および公開前に確認する。ライセンス確認を技術選定の完了条件に含める。

---

## 9. 方式選定とフォールバック

### 9.1 方式B（暫定主軸）

PS2Recompによるguest code再コンパイルを活用し、GS・音声・入力および不足するPS2サービスを独自置換する。既存調査成果を最大限利用できるため現時点の主軸とする。

### 9.2 方式C（フォールバック）

方式Bが原作対戦の再現、runtime保守、決定論性のいずれかで成立しない場合、PCSX2観測とコード/データ解析を基準に対戦ロジックを再実装する。Cへの移行時も、入力・描画・音声・rollback・asset層の分離方針は維持する。

### 9.3 方式D

PCSX2自体をrollback対象とする案は追加候補として調査可能だが、当初要求の「PCSX2/BIOSに依存しない単体ネイティブアプリ」と競合する。採用には別途ユーザー承認が必要であり、本設計の製品方式には含めない。

### 9.4 方式決定ゲート

- G1: PS2Recomp/runtimeでゲーム初期化・描画ループが安定継続する。
- G2: 対戦1試合を完走し、PCSX2と主要なフレーム/挙動を比較できる。
- G3: 決定論性5試験を通過する。
- G4: PCSX2の保存状態再実行比較を行い、原作観測基盤の信頼性を確認する。

G1/G2が不合格なら方式Cを主軸に再比較する。G3不合格ならGGPO本実装へ進まない。各ゲートの合格は証拠ログ・再現手順・テスト結果を添えて判定する。

---

## 10. 検証・受け入れ設計

### 10.1 先行検証（調査継続中）

- callback stackの実行時範囲を記録し、main stackとの重複を直接証明/否定する。
- callback stack隔離案を実験ブランチで評価し、tick 130以降の実行継続と画面到達を確認する。
- unresolved JR/JALR、syscall番号、関数境界を解析し、静的control-flowと動的traceを照合する。
- PCSX2を導入し、同一ISO・同一入力で初期化から対戦画面まで観測する。
- R006で代表的なキャラクター素材1体分と背景1点を抽出・表示可能にする。
- 原作の1フレーム進行とnative側の状態/画面を比較する。

### 10.2 決定論性ゲート（GGPO前提）

R009の試験を正式な受け入れ条件とする。

1. 同一初期state＋同一入力列600 frameの最終hash一致。同一プロセス内・プロセス間・マシン間で各3回。
2. 任意frameでsave→load→同一入力再実行し、保存時点以降のhash一致。
3. save/restoreを100回繰り返してもstate driftがない。
4. 描画/音声なしのheadless 1-frame stepが可能。
5. ローカル2プロセスrollback試験で、意図的な入力遅延・予測誤りを注入してもdesync 0。

### 10.3 ゲーム再現の受け入れ

- キャラクター選択・対戦開始・ラウンド終了・勝敗判定を完走
- 全プレイアブルキャラクターを段階的に追加し、キャラクター別回帰テストを実施
- 移動・ジャンプ・攻撃・防御・必殺技・ゲージ・キャンセル等をPCSX2実測と比較
- 同一入力列で主要状態・フレーム画像の差分を記録
- 未解析・不一致の項目は既知問題として残し、完了扱いしない

---

## 11. 開発段階と成果物

| 段階 | 主目的 | 主な成果物 | 次段階へ進む条件 |
|---|---|---|---|
| Phase 00–05 | 調査・方式決定 | 本書、調査報告、方式比較、リスク一覧 | G1/G2/G3/G4の評価根拠 |
| Phase 06 | 対戦runtime/ゲーム実装 | 起動可能なnative prototype、1キャラ対戦 | 対戦フロー・比較テスト |
| Phase 07 | 高画質化 | asset pipeline、manifest、HD素材 | 原作素材との対応・fallback |
| Phase 08 | 決定論性/SaveState | state serializer、hash、headless step | R009の5試験合格 |
| Phase 09 | ローカルrollback | GGPO adapter、2-process test | rollback desync 0 |
| Phase 10 | オンライン | transport、P2P/relay、session | 別PC対戦・切断処理 |
| Phase 11 | 回帰/品質 | automated test suite、compatibility matrix | 対象機能の回帰合格 |
| Phase 12 | 製品化 | installer/package、設定、ライセンス文書 | Windows単体起動・配布監査 |

本書は各Phaseの実装許可を意味しない。Phase 06以降はユーザーの明示的な開始指示後に着手する。

---

## 12. リスクと対応

| リスク | 影響 | 対応 |
|---|---|---|
| PS2RecompのL1 decode成功と意味論一致の乖離 | ゲーム進行/対戦挙動の誤り | 命令別テスト、PCSX2差分、誤値issue修正 |
| callback/EE scheduler/stack管理不備 | 起動停止・メモリ破壊 | stack範囲・thread/callback trace、runtime修正 |
| GS/VU/DMA再現負荷 | 画面未表示・性能不足 | 実使用機能を特定、最小再現、代替backend比較 |
| guest stateの保存漏れ | rollback desync | 状態分類、hash差分、反復restore試験 |
| PCSX2観測値の誤認 | 誤ったゲーム仕様DB | 実験再現、複数条件、根拠と確度を記録 |
| asset formatの誤解析 | 素材破損・誤対応 | サンプル全数検証、round-trip/decoder test |
| AI補完によるデザイン変化 | 原作再現性低下 | 原作素材fallback、目視/差分レビュー |
| OSSライセンス/派生物 | 配布停止・法的問題 | dependency inventory、配布前レビュー |
| README/Memory Bankの陳腐化 | エージェントの誤作業 | タスク完了時に正本を同期し、根拠リンクを残す |

---

## 13. リポジトリ文書・実装配置方針

既存の `hokuto-convert` の構成を尊重し、新規リポジトリを作らない。

- `docs/BASIC_DESIGN.md`: 本書
- `docs/PROJECT_SPEC.md`: ユーザー要求仕様の正典。基本設計で勝手に上書きしない
- `docs/ARCHITECTURE.md`: 実装方式・層構造の詳細。方式決定時に本書と整合
- `docs/RESEARCH_RESULTS.md`: 調査結果と根拠
- `docs/RECOMPATIBILITY.md`: PS2Recomp適合性
- `docs/GAME_MECHANICS.md`: ゲーム仕様・フレームデータ
- `docs/GRAPHICS.md`: GS・素材・高画質化
- `docs/NETWORK.md`: rollback・通信
- `docs/TEST_STRATEGY.md`: 検証仕様
- `docs/ai/`: タスク、判断記録、既知問題、参照情報
- `scratch/`: ローカル実験物。原則Git管理外
- `src/`・`tools/`・`tests/`: Phase 06以降、既存構成・AGENTS.mdを確認してから追加

---

## 14. 本書の未確定事項と改訂条件

次の事項は詳細設計で確定する。
1. PS2Recompの採用可否、commit SHA、必要なfork差分
2. callback stack修正の正しい実装とEE schedulerの意味論
3. guest codeから使用されるsyscall・IOP・DMA・SIF・VU・GS機能の完全一覧
4. GS置換層のコマンドモデルと最終描画API
5. 対戦ロジックの状態モデルとゲーム仕様DBのschema
6. 全状態保存対象・state hash対象・serialization format
7. GGPO adapterの具体API、rollback window、input delay設定
8. オンラインtransport、NAT traversal、relay、matchmaking
9. AI高画質化モデル・品質評価・GPU/CPU前処理要件
10. 製品配布形態とOSS/著作権/商標上の確認事項

各項目は、根拠資料・確度・決定者・決定日を記録する。重要な方式変更は `docs/ai/decisions/` にADRとして残す。

## 15. 次の作業提案（調査フェーズ）

本書作成後も、実装へ先走らず次を優先する。

1. KI-20261126-07のcallback stack overlap仮説を追加traceで確定し、隔離案を実験検証する。
2. R003/R004でunresolved indirect branch・syscall・SCE呼び出しを確定する。
3. PCSX2を導入し、R005のDebugger/PCSX2-MCP観測を実測化する。
4. R006でPALH/TEXH/VAGp等のdecoder仕様を確定し、代表素材の抽出・表示まで確認する。
5. 方式BのG1/G2と方式Cの比較に必要な証拠を揃え、Phase 05の最終方式を決める。
6. 決定論性の設計は先行可能だが、GGPO本実装はG3合格まで行わない。

---

**改訂履歴**
- v0.1 (2026-11-26): 現行要求仕様・調査結果・暫定方式Bを統合した基本設計案を作成。未確定事項、ゲート、実装開始制約を明記。
