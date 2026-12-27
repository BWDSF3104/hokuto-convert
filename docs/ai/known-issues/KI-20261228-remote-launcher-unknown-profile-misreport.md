# remote launcher の unknown profile を起動失敗として誤報告する（未解決）

- 症状: `hist_current_ggpo_livegen_114_r4` の投入が2回とも `scheduled task ... did not reach Running within 15 seconds` で失敗した。
- 根本原因: .114 の `\\192.168.2.114\Build\relay\profiles.json` に新 profile（`hist-current-ggpo-livegen-114-r4`）が同期されておらず、worker が `error: unknown profile` で exit 4 し、scheduled task が 15 秒以内に Ready へ戻った。launcher は worker の即時終了を起動失敗として報告する。
- 対処: ローカル `tools/build/profiles/relay-profiles.json` を .114 relay へ同期し、標準経路で再投入して running を確認した。
- 恒久対策（未実施）: profile 追加時は relay への同期と `check_relay_profiles.py` の drift チェックを投入前に実施する。worker 即時終了時は launcher が worker のエラー出力も拾い、原因を区別して報告できるようにする。
