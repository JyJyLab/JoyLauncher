Joy Launcher 테마 폴더 / Theme folder

[한국어]
테마 하나 = 이 안의 폴더 하나입니다. 예) themes/MyTheme/
  backgrounds/<롬 폴더 이름>.jpg|png   카테고리 배경 (예: backgrounds/GBA.jpg -> /roms/GBA)
  backgrounds/favorites.jpg            즐겨찾기 카테고리 배경 (홈브루 즐겨찾기는 hbfav)
  backgrounds/default.jpg              "게임 목록이 없습니다" 화면 배경
  logos/<롬 폴더 이름>.png             게임 목록 제목 대신 표시할 로고 (선택)
  theme.txt                            dim=0~255 (배경 어둡게), <카테고리 이름>=<그림 파일 이름>
  bgm/<곡>.mp3|ogg                     테마 BGM (선택): BGM · 소리 설정에서 "테마 BGM" 을 고르면 이 테마를 쓰는 동안 재생
배경이 없는 카테고리는 테마를 끈 화면으로 보입니다.
폴더·파일 이름은 영문(ASCII)을 권장합니다. Y 옵션 > 테마 설정에서 고릅니다.
  layout.txt                           화면 구성 바꾸기 (격자, 위치, 글꼴·색): 테마_레이아웃.md
자세한 방법: 테마_만들기.md (릴리스 zip) / github.com/JyJyLab/JoyLauncher/blob/main/docs/테마_만들기.md

[English]
One theme = one folder in here, e.g. themes/MyTheme/
  backgrounds/<rom folder>.jpg|png   category background (e.g. backgrounds/GBA.jpg -> /roms/GBA)
  backgrounds/favorites.jpg          Favorites category background (Homebrew Favorites: hbfav)
  backgrounds/default.jpg            background of the "No games found" screen
  logos/<rom folder>.png             logo shown instead of the game list title (optional)
  theme.txt                          dim=0-255 (darken backgrounds), <category name>=<image file name>
  bgm/<song>.mp3|ogg                 theme BGM (optional): plays while this theme is in use when "Theme BGM" is chosen in BGM / sound
Categories without a background look like the no-theme screen.
Use ASCII folder and file names. Pick a theme in Y Options > Theme.
  layout.txt                         change the screen layout (grids, positions, fonts, colors): theme-layout-en.md
Details: theme-guide-en.md (release zip) / github.com/JyJyLab/JoyLauncher/blob/main/docs/theme-guide-en.md
