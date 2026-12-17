# headless seat 実現可能性（.114 online seat blocker 解消方式の判断材料）

- 作成: 2026-12-18（.114 seat blocker root cause 特定（experiment 0100542・headless GLFW window 作成 abort）の続き・**判断材料のみ・実装なし・決定/実装着手/既定化なし**）。
- 背景: .114（headless relay）で runner が `WARNING: GLFW: Failed to determine Monitor to center Window` の直後に abort（stderr 空・`launch-runner fail_at=runner`）。seat1(.104) 同時 run は `waitForPeerSync timeout 90000ms (peer never reached RUNNING)`＋`loop end frames=6501 inBattle=0`。解消方式の静的解析＋virtual display 比較＋推奨。

## 1. window 生成箇所と依存範囲（静的解析・vendor `scratch/vendor_unified/PS2Recomp`）

| 依存 | 箇所 | 内容 | headless 影響 |
|---|---|---|---|
| raylib window（GLFW） | `ps2_runtime.cpp:1161`（windowed）/`:1135`（vita） | `InitWindow(hostW,hostH,title)`。`PS2X_DISPLAY_MODE`（windowed/borderless）・`PS2X_DISPLAY_WIDTH/HEIGHT`・`PS2X_WINDOW_X/Y`。borderless は InitWindow 後に monitor _enum（`:1164-1173`） | **headless の第一失敗点**。monitor 不在で GLFW が window 生成不能→abort（.114 out log 終端と一致） |
| raylib audio | `ps2_runtime.cpp:1187` | `InitAudioDevice()` | window とセット。headless では無音で可 |
| raylib overlay 描画 | `ps2_runtime.cpp:5869/5894` | `BeginDrawing()`/`EndDrawing()`（per-frame overlay） | window 依存。headless ではスキップ可 |
| GS 描画出力 surface | `gs_pcsx2_backend.cpp:687/702`（`createChildWindow`） | raylib window を parent に Win32 child window（失敗時 overlapped fallback）。addendum-21 で seat2 `child_window_create_failed` 診断済 | GS 描画が child window に blit。headless では child 作成も失敗しうる |
| frame capture | `ps2_runtime.cpp:5516-5543`（`captureR013DumpFrame`→`s_r013LastFrame`→`ExportImage`＋`pcsx2gs::snapshot` fallback） | **GS framebuffer（メモリ）起点** | **raylib window 非依存**。headless でも capture 可 |
| 入力 | `ps2_pad.cpp`（HID）／script 入力 | HID は window 非依存。raylib gamepad fallback のみ window 依存 | script 入力で headless 可 |

**結論**: window 依存は「raylib InitWindow（第一失敗点）＋overlay 描画＋GS child window blit」に限定的。**capture と入力は window 非依存**。GS framebuffer はメモリ起点のため offscreen 描画は(plausible)。

## 2. 解消案 A: hidden/offscreen window・window 生成 env ゲート化

- **GLFW_VISIBLE=FALSE（hidden window）単体**: raylib `InitWindow` に hidden hint を直接 exposeしない。InitWindow 後に hide でも、headless（monitor 不在・session 非インタラクティブ）では **InitWindow 自体が失敗しうる**ため単体では不十分可能性大。
- **window 生成自体の env ゲート化**（例 `PS2X_HEADLESS=1`・**既定 OFF・OFF 時挙動不変**）:
  - `InitWindow`/`InitAudioDevice`/`SetTargetFPS`/`BeginDrawing`/`EndDrawing` をスキップ。
  - GS backend を offscreen 化（child window 作成せず framebuffer のみ生成）。
  - capture は memory 起点でそのまま機能。入力は script/HID でそのまま。
- **成立性**: GS framebuffer がメモリ起点（capture が `s_r013LastFrame` を読む）ため offscreen 描画は(plausible)。**pcsx2gs の offscreen render path（HWND 無しで framebuffer を生成できるか）は実装時確認要**（静的では未確定）。
- **決定論への影響**: guest 実行は決定論 scheduler（frame ベース）。window skip は host pacing のみ変え、`PS2X_PCSX2GS_VSYNC=0` で vblank は software 起点→**決定論リスク low-moderate**。実装後は決定論ゲート（state compare DETERMINISTIC・common range）の verification run 必須。
- **変更範囲/工数見積り**: `ps2_runtime.cpp`（InitWindow 領域 1134-1198＋BeginDrawing/EndDrawing 5869/5894＋audio 1187）約 50-100 行＋`gs_pcsx2_backend.cpp`（offscreen open）約 20-40 行。**工数: 半日〜1 日＋.114 検証 run**。vendor code 変更を伴う（既定 OFF で既存挙動不変）。

## 3. 解消案 B: virtual display 方式

- .114 に virtual display driver / USB dummy plug を導入し monitor を供給→GLFW `InitWindow` 成功・**コード変更なし**。
- **.114 側変更範囲**: driver 導入/設定（コード外・環境変更）。
- **録画環境への影響**: 追加 monitor として認識され録画対象/表示が乱れる可能性・recording schedule（EpgDataCap_Bon/AmatsukazeGUI・next recording）との競合リスク。**非接触制約（録画プロセス非接触）に抵触しやすい**。
- **工数**: driver 導入＋検証（コード外だが .114 環境変更＋録画リスク評価）。

## 4. 比較と推奨

| | 案 A（env ゲート headless・既定 OFF） | 案 B（virtual display） |
|---|---|---|
| code 変更 | あり（vendor・既定 OFF で既存不変） | なし |
| .114 表示/録画環境 | 非接触（表示変更なし） | 表示変更あり＝録画リスク |
| 再現性 | headless として再現可能 | driver 依存 |
| 決定論 | verification run 要（low-moderate risk） | 実機同等（risk 低） |
| 工数 | 半日〜1 日＋検証 run | driver 導入＋検証 |

**推奨: 案 A（env ゲート headless・既定 OFF）**。理由: (1) .114 の録画環境を非接触で維持できる（案 B は表示変更で録画リスク）；(2) 既定 OFF で既存挙動不変＝方針変更なし；(3) headless relay machine として再現可能。**案 A が不成立（pcsx2gs offscreen render が成立しない）場合の fallback が案 B**。
- **判断待ち**: 案 A の code 変更着手（＝vendor 修正＋決定論 verification）はユーザー判断。本 doc は判断材料のみで実装・既定化はしない。

## 5. 未確定（実装時確認）

- pcsx2gs の offscreen render path（HWND 無し framebuffer 生成）の成立性。
- raylib overlay（BeginDrawing/EndDrawing）を headless で完全スキップした際の描画副作用。
- 決定論ゲート通過（verification run）。

## 6. pcsx2gs offscreen 成立性の静的深掘り（2026-12-18 追記・コード変更なし）

**backend は window 必須・offscreen フォールバックなし（証拠）**:
- `gs_pcsx2_backend.cpp:607` `m_child = createChildWindow(parent)` → `:609-614` `if (!m_child) { printf("[pcsx2gs-fallback] child_window_create_failed"); freeModule(); return false; }`。**child window 両失敗時 open 失敗（GS 非活性）で、offscreen 続行パスが無い**。
- `createChildWindow`（`:668-712`）: `:687` child（`WS_CHILD|WS_VISIBLE`・parent 依存）→ 失敗時 `:698-700` child_err 記録（addendum-21）→ `:702` overlapped fallback → 両失敗 `:710-711` nullptr。
- hwnd 伝播: `:617` `m_params.hwnd = m_child` → pcsx2gs open。`pcsx2gs_api.h:16` `void *hwnd; // window to render into (a child of the game window)`。**pcsx2gs は hwnd へ描画**（open 引数）。
- snapshot: backend `:295-319` `snapshot()` は worker にキュー → `:752-753` `m_api->snapshot(path)`。`pcsx2gs_api.h:158` `int (*snapshot)(const char *path)`。snapshot は GS 描画出力（framebuffer）を png 化＝**描画（window 必須）が前提**。capture（ps2_runtime.cpp:5516-5543）は`s_r013LastFrame`（GS readback メモリ）起点だが、その GS 自体が window 必須。

**pcsx2gs offscreen（hwnd=null）は静的確認不能**: ref ツリー（`third_party/pcsx2gs_ref/pcsx2-gs`）は `include/pcsx2gs_api.h`＋compat/resources のみで **open/snapshot の impl 不在**（prebuilt dll）。`hwnd=null` が成立するか repo 静的では判定不能 → **probe（hwnd=null で open 成功＋framebuffer 生成するか）が必要**。

**headless 最小限の stub/分岐（案 A 成立時）**: (1) raylib InitWindow/overlay/audio skip（`ps2_runtime.cpp:1134-1198`・5869/5894）；(2) `gs_pcsx2_backend.cpp:609-617` で `m_child=null` 許容＋`hwnd=null` 伝播分岐；(3) **前提: pcsx2gs が hwnd=null で offscreen 描画できる（未確認・probe 必須）**。

**成立しない場合の阻害箇所**: `gs_pcsx2_backend.cpp:609-614`（window 必須・return false）＋pcsx2gs open の hwnd 依存（impl 不在で確認不能）。headless では GS 初期化不能→runner abort（現状の .114 失敗と整合）。

**推奨更新（本追記により）**: 案 A は **pcsx2gs hwnd=null probe（最小分岐＋run・ユーザー判断）で不確実性解消してから着手**。probe 不成立なら案 B（virtual display・recording 影響評価付き）。**録画非接触を最優先する順序＝案 A probe→成立で案 A、不成立で案 B**。案 B はコード変更不要だが .114 表示変更＝録画リスク。

## 7. pcsx2gs hwnd=null probe 実施設計（2026-12-18 追記・probe 実施/コード変更なし・設計のみ）

**最小分岐の正確な変更箇所**:
- `gs_pcsx2_backend.cpp:609-614`（`if (!m_child) { printf child_window_create_failed; freeModule(); return false; }`）: headless env 時のみ「warn して続行」に分岐し、`:617 m_params.hwnd = m_child` で `hwnd=null` を pcsx2gs open へ伝播可能にする。OFF 時は現状どおり `return false`。
- `ps2_runtime.cpp:1134-1198`（InitWindow/InitAudioDevice/SetTargetFPS）＋`:5869/5894`（BeginDrawing/EndDrawing）: headless env でスキップする分岐。OFF 時は現状どおり window 生成＋描画。

**env ゲート名**: `PS2X_HEADLESS_SEAT=1`（**既定 OFF・OFF 時既存挙動不変**）。

**既定 OFF 時挙動不変確認方法**: (1) env 未設定で既存 local 2-seat loopback run（`online_battle_start.ps1`）を実行し `[pcsx2gs-open] child!=null`・`[display] mode=windowed`・`session established`・`loop end frames>=target` が probe 前と同一＝分岐が OFF で効いていない；(2) git diff で headless 分岐がすべて env ゲート内（OFF 時コードパス差分なし）であることを確認。

**成功／失敗判定証拠**:
- 成功: `[pcsx2gs-open]`（api_open_done）＋framebuffer 生成（`snapshot` png 出力 or `s_r013LastFrame` 非空・`capture_f*.png`）＋`[r013:pcsx2-snapshot] ok=0`＋**決定論比較**（state compare DETERMINISTIC・common range・2 run 同一 hash）。
- 失敗: `api_open_failed`／`[pcsx2gs-fallback] open_failed`／snapshot ok!=0／framebuffer 空／決定論不一致。

**失敗時の切り戻し**: env 未設定（既定 OFF）＝分岐を効かせないだけで既存挙動に完全復元（恒久変更なし・env ゲート内分岐のため OFF で无影響）。headless 分岐自体は probe 用・採用判断はユーザー判断。

**.114 事前確認と録画非接触**: probe 前に `check_remote_host_state.ps1` で host gate PASS・recording=False・free>=2GB を確認。録画プロセス（EpgDataCap_Bon・AmatsukazeGUI）は**非接触**（起動/停止/設定変更しない）。判定 exe／正典 release exe **非上書き**（probe は dev exe・gate 通過 exe を明示）。probe は .114 headless（window 作成不能環境がそのまま probe 環境）で実行。

**probe 自体の実施とコード変更はしない**（本 doc は設計のみ・実施はユーザー判断）。