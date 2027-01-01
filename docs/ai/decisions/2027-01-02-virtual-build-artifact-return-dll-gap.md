# Virtual-HID build artifact-return DLL gap (2027-01-02)

- Build `virtual-hid-judge-114-fresh-20270101`: exit 0.
  Exe SHA256 `0AE115B70B80FD18D9D60B65ED6E15E2A482A39309C4FADF2607928BB9330233`,
  size 58059776, vendor head `0a6559f`, manifest
  `main_release_ltcg_114_virtual_build` flagcheck PASS,
  run-exe gate RELEASE_OK. .114 and .104 returned hashes match.
- First negative-A attempt (2027-01-02 03:36): seat1 crashed
  immediately with exit `-1073741515` (DLL_NOT_FOUND). Cause:
  the .104 artifact return contained only the exe and manifest;
  the runtime DLLs (SDL2, avcodec, GGPO, ...) were present only
  in the .114 build dir. seat2 ran unconnected and ended
  `inBattle=0` (charselect-sync barrier timeout).
- Fix: copied all `*.dll` from `scratch/build/release_ltcg_replay`
  into the local virtual build Release dir; `SDL2.dll` SHA256
  matches .114 (`9B856345...`). Negative A relaunched.
- Virtual mode itself verified on seat2 in the first attempt:
  `[input:virtual] status=parse seat=2 entries=37`, local-input=virtual.
