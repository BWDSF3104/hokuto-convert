# secret 認証の実装要否と方式（2026-12-30・設計のみ・未実装）

**Date**: 2026-12-30

## 結論

- 公開 broker を使う前に実装が要る。現行 `ggpo_nat_mqtt.cpp` は単一トピック `hokuto/room/<room>` への平文 payload（`seat=;ggpo=;ip=;port=`）で、retain 上書きによる endpoint 誘導を防げない。
- `PS2X_GGPO_ROOM_SECRET` はランチャーが設定するが、runtime は未消費。接続コードの同値化確認と認証を混同しない。

## 方式（2026-12-24 §3.1.1 に基づく）

1. ホストが 16 バイト以上のランダム secret を生成する。参加側は接続コード交換で受け取る。secret は payload に平文で送らない。
2. payload は正規化した JSON（`senderId, seat, ggpo_port, external_ip, external_port, nat_type`）＋ `nonce`（64 bit 乱数）＋ `timestamp`（Unix 秒）を HMAC-SHA256 で署名し、`sig` を送る。
3. 受信側は secret で再計算して照合する。`timestamp` が ±60 秒以内かつ nonce 未使用の場合のみ受理する。使用済み nonce はセッション中キャッシュし、期限切れ・重複は破棄して `[nat:mqtt]` に記録する。
4. トピックは送信者単位（`hokuto/room/<room>/<seat>/info`）に分ける。単一トピックの retain 上書きでは相手公告を失い得る。
5. セッション終了／失敗時は同トピックへ空 retain publish で自分のエントリを削除する。削除失敗も記録する。
6. 脅威モデル: HMAC は endpoint スプーフィングを防ぐ。公開 broker での IP:port 盗聴は防がない（既知制約）。

## 変更範囲（未実施）

- `ggpo_nat_mqtt.{h,cpp}`: 署名・照合・nonce キャッシュ・期限判定・retain 削除。
- `ggpo_nat.cpp` `configFromEnv()`: `PS2X_GGPO_ROOM_SECRET` の読み取り。
- `ggpo_session.cpp`: secret を `mqttExchange` へ渡す。
- ランチャーは既に `-NatRoomCode` で env を設定する（変更不要）。

## 検証（未実施）

- ローカル broker スタブで署名照合・期限外破棄・nonce 重複破棄・retain 削除を単体検証する。public broker への接続はしない。

## 停止条件

- secret 認証実装前は公開 broker を使わない。外部公開を伴う設定変更は自己判断で実施しない。
