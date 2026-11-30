## JoyRomName v1.0.0 — 한글 롬 이름 정리 (조이런처 보조 프로그램)

스위치는 SD 카드의 한글 파일·폴더 이름을 읽지 못해 게임이 실행되지 않습니다.
PC 에서 롬 폴더의 한글 이름을 로마자로 바꾸고, 목록 파일의 경로를 함께 고칩니다. 게임 목록에 보이는 이름은 한글 그대로 남습니다.

- **윈도우**: `JoyRomName_1.0.0_windows.zip` — SD 의 롬 폴더를 `JoyRomName.exe` 위에 끌어 놓기 → 미리보기 → `y`
- **리눅스**: `JoyRomName_1.0.0_linux.zip` — `./joyromname <폴더>` (미리보기), `--apply` (적용)
- 함께 고침: gamelist.xml·metadata.pegasus.txt 경로, m3u·cue, /JoyLauncher 데이터
- 되돌리기: `joyromname --undo <폴더>/joyromname_undo_<날짜>.txt`

자세한 설명: 압축 안의 `롬_이름_정리.md`

---

JoyRomName converts Korean file/folder names in ROM folders to romanized names (the Switch cannot read Korean file names) and updates gamelist.xml / metadata.pegasus.txt / m3u / cue paths. Display names stay in Korean. Windows: drag the ROM folder onto JoyRomName.exe.
