# load dirty リスト完全性契約（2026-12-23・設計のみ・実装しない）

`load-reduction-design.md` の前提として、save 側 dirty リストの完全性を
定義する。sanity check だけでは取りこぼしを検出できないため、
差分基準の明文化・書き込み経路網羅性監査・anchor 寿命／所有権の確定を先行する。

## 差分基準

- dirty リストの差分基準は **anchor（直前の full save）からの変更ページ集合**。
  live rdram との差分ではなく、anchor の実内容との差分で定義する。
- 書き込み経路網羅性監査: rdram への書き込み経路（guest store・MMIO・
  DMA・VU・host callback）を全て列挙し、各経路が dirty リストに記録される
  ことを確認する。監査に漏れた経路があれば dirty リストは完全でない。
- anchor 寿命／所有権: anchor は delta チェーンの基点であり、anchor が
  破棄されたら dirty リストは無効になる。anchor の寿命と所有権を確定し、
  anchor が無い場合は全量コピーへフォールバックする。

## 理論上限の再計算

- `memcpy_us` mean 2,819µs から再計算する（base avg ~3,400µs は
  `restoreStateExceptRdram` 等を含む近似値であり、コピー部分の上限は
  2,819µs とする）。
- dirty 率の差異: probe の相違率は mean 0.0005（0.05%）だが、
  `saveStateDelta` の dirty ページ記録は 3.55%（§6.100・n=817）。
  両者の差は「live からの差分」と「anchor からの差分」の基準の違いであり、
  dirty リストの差分基準を anchor からの変更ページ集合と明文化することで解消する。

## 判定基準

- 書き込み経路網羅性監査に漏れがあれば dirty リスト方式は不採用。
- anchor の寿命／所有権が確定しない場合は実装しない。
- sanity check は取りこぼしを検出できないため、完全性の根拠は監査と
  anchor 寿命の確定に置く。
