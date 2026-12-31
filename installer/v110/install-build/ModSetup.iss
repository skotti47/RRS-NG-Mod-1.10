[Setup]
AppId=RRSNG.Mod.110
AppName=RRS NG Mod
AppVersion=1.0.1 FIX
AppVerName=RRS NG Mod 1.0.1 FIX (RRS 1.10)
AppPublisher=RRS NG
VersionInfoVersion=1.0.4.4
VersionInfoProductVersion=1.0.4
VersionInfoProductTextVersion=1.0.1 FIX
VersionInfoTextVersion=1.0.1 FIX
VersionInfoProductName=RRS NG Mod 1.0.1 FIX
UninstallDisplayName=RRS NG Mod 1.0.1 FIX (RRS 1.10)
DefaultDirName={code:DefaultRoot}
UsePreviousAppDir=no
DisableDirPage=no
AppendDefaultDirName=no
DisableProgramGroupPage=yes
OutputDir=..\output
OutputBaseFilename=RRS_NG_Mod_1.0.1_FIX_Stock_for_RRS_1.10_Setup
ArchitecturesAllowed=x64compatible
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
WizardStyle=modern
Compression=lzma2/fast
SolidCompression=yes
CloseApplications=no
RestartApplications=no
UninstallFilesDir={app}\rrs-ng-mod\installer
AllowNoIcons=yes
ChangesEnvironment=no
DisableWelcomePage=no
SetupLogging=yes
ShowLanguageDialog=no
InfoBeforeFile=ModInstallInfo_RU.txt
[Languages]
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
[Tasks]
Name: "stockturnouts"; Flags: unchecked; Description: "Анимация стрелок проверенных вариантов экспериментального полигона (если исходные файлы совпадают)"
Name: "rostovturnouts"; Description: "Ростовский узел — разрешить установку визуальной анимации стрелок и изменение привязок моделей (с резервной копией)"; Flags: unchecked; GroupDescription: "Дополнительно: только для совпадающего маршрута. Топология, сигнализация и физика не изменяются."
[Files]
Source: "RRSNGViewerProxy.exe"; DestDir: "{app}\rrs-ng-mod\install"; Flags: ignoreversion solidbreak
Source: "payload\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "stock-turnouts\experimental-polygon_v2.0\ng_turnouts.json"; DestDir: "{app}\routes\experimental-polygon_v2.0"; Flags: onlyifdoesntexist uninsneveruninstall; Check: NeedSourcePolygon
Source: "stock-turnouts\experimental-polygon_v2.0\ng_turnouts\*"; DestDir: "{app}\routes\experimental-polygon_v2.0\ng_turnouts"; Flags: onlyifdoesntexist uninsneveruninstall recursesubdirs createallsubdirs; Check: NeedSourcePolygon
Source: "..\..\rostov-addon\RostovPatch.exe"; DestDir: "{app}\rrs-ng-mod\install"; Flags: ignoreversion solidbreak
Source: "..\..\rostov-addon\payload\gate.tsv"; DestDir: "{app}\rrs-ng-mod\install\rostov-stage"; Flags: ignoreversion; Check: NeedRostov
Source: "..\..\rostov-addon\payload\objects.patch"; DestDir: "{app}\rrs-ng-mod\install\rostov-stage"; Flags: ignoreversion; Check: NeedRostov
Source: "..\..\rostov-addon\payload\map.patch"; DestDir: "{app}\rrs-ng-mod\install\rostov-stage"; Flags: ignoreversion; Check: NeedRostov
Source: "..\..\rostov-addon\payload\assets.tsv"; DestDir: "{app}\rrs-ng-mod\install\rostov-stage"; Flags: ignoreversion; Check: NeedRostov
Source: "..\..\rostov-addon\payload\ng_turnouts.json"; DestDir: "{app}\rrs-ng-mod\install\rostov-stage"; Flags: ignoreversion; Check: NeedRostov
Source: "..\..\rostov-addon\payload\ng_turnouts\*"; DestDir: "{app}\rrs-ng-mod\install\rostov-stage\ng_turnouts"; Flags: ignoreversion recursesubdirs createallsubdirs; Check: NeedRostov
[Code]
const
  RostovHelperSHA = '5F6731322431448CAAAD8A963AD857D9B8E3F9BD062A4946A54802C35E317673';
  StockOldViewerSHA = '63324EDF6DB0676DBD712AF7DE3E1739B604237AAFDFA5E135E0397CE8EACA77';
  StockNewViewerSHA = '63324EDF6DB0676DBD712AF7DE3E1739B604237AAFDFA5E135E0397CE8EACA77';
  StockOldLauncherSHA = 'A435516AF6C61A943D9690CF6E4B4ED087A73BA929879AA286295C339D1491BD';
  StockNewLauncherSHA = 'A435516AF6C61A943D9690CF6E4B4ED087A73BA929879AA286295C339D1491BD';
  StockOldSimulatorSHA = '3B23036691A20660604AC82B07084403B9CE8B1EC38BB9EB97A51713E5EF072A';
  StockNewSimulatorSHA = '3B23036691A20660604AC82B07084403B9CE8B1EC38BB9EB97A51713E5EF072A';
  ProxySHA = '064DEE6C0FC023DA67E9BACB86671A286FC2B50D12DC76FD43EAAA760BFA9B19';
var
  StockViewerSHA: String;
  PolygonVariant: Integer;
  KtxVerified: Boolean;
  ChecksDone: Boolean;
  RostovVerified: Boolean;

function NativeAttributes(FileName: String): Cardinal;
external 'GetFileAttributesW@kernel32.dll stdcall';

function NativeMoveFileEx(ExistingFile, NewFile: String; Flags: Cardinal): Boolean;
external 'MoveFileExW@kernel32.dll stdcall';

function DefaultRoot(Param: String): String;
begin
  Result := ExpandConstant('{sd}\RRS 1.10');
end;

function PathHasNoReparse(P: String): Boolean;
var
  Parent: String;
  A: Cardinal;
begin
  Result := False;
  if Length(P) < 3 then Exit;
  repeat
    A := NativeAttributes(P);
    if A = $FFFFFFFF then Exit;
    if (A and $400) <> 0 then Exit;
    Parent := ExtractFileDir(P);
    if (Parent = P) or (Parent = '') then Break;
    P := Parent;
  until False;
  Result := True;
end;

function VerifyFile(P, Expected: String): Boolean;
begin
  Result := False;
  if not FileExists(P) then Exit;
  if not PathHasNoReparse(P) then Exit;
  try
    Result := CompareText(GetSHA256OfFile(P), Expected) = 0;
  except
    Result := False;
  end;
end;

function RunningError(R, Helper: String): String;
var ExitCode: Integer;
begin
  Result := '';
  if not VerifyFile(Helper, ProxySHA) then begin
    Result := 'Не удалось проверить служебный файл мода.';
    Exit;
  end;
  if not Exec(Helper, '--rrs-ng-mod-check-running "'+R+'"', R, SW_HIDE, ewWaitUntilTerminated, ExitCode) then begin
    Result := 'Не удалось проверить запущенные процессы RRS.';
    Exit;
  end;
  if ExitCode <> 0 then
    Result := 'Закройте штатный лаунчер, симулятор, Viewer и диспетчерскую RRS перед установкой/удалением мода. Если доступ к процессам ограничен, закройте остальные запущенные копии RRS.';
end;

function OnlyUiResidue(P: String): Boolean;
var F: TFindRec;
begin
  Result := False;
  if FileExists(P) then Exit;
  if not DirExists(P) then begin Result := True; Exit; end;
  if not PathHasNoReparse(P) then Exit;
  if FindFirst(P+'\*',F) then begin
    try
      repeat
        if (F.Name <> '.') and (F.Name <> '..') then begin
          if CompareText(F.Name,'bin') <> 0 then Exit;
          if not DirExists(P+'\bin') or not PathHasNoReparse(P+'\bin') then Exit;
        end;
      until not FindNext(F);
    finally
      FindClose(F);
    end;
  end;
  if DirExists(P+'\bin') and FindFirst(P+'\bin\*',F) then begin
    try
      repeat
        if (F.Name <> '.') and (F.Name <> '..') then begin
          if CompareText(F.Name,'imgui.ini') <> 0 then Exit;
          if not FileExists(P+'\bin\imgui.ini') or not PathHasNoReparse(P+'\bin\imgui.ini') then Exit;
        end;
      until not FindNext(F);
    finally
      FindClose(F);
    end;
  end;
  Result := True;
end;

function KnownViewerSHA(P: String): String;
begin
  Result := '';
  if VerifyFile(P,StockOldViewerSHA) then Result := StockOldViewerSHA
  else if VerifyFile(P,StockNewViewerSHA) then Result := StockNewViewerSHA;
end;

function StockBuildViewerSHA(R: String): String;
begin
  Result := '';
  if VerifyFile(R+'\bin\viewer.exe',StockOldViewerSHA) and
       VerifyFile(R+'\bin\launcher.exe',StockOldLauncherSHA) and
       VerifyFile(R+'\bin\simulator.exe',StockOldSimulatorSHA) then
    Result := StockOldViewerSHA
  else if VerifyFile(R+'\bin\viewer.exe',StockNewViewerSHA) and
       VerifyFile(R+'\bin\launcher.exe',StockNewLauncherSHA) and
       VerifyFile(R+'\bin\simulator.exe',StockNewSimulatorSHA) then
    Result := StockNewViewerSHA;
end;

function ValidateRoot(R: String): String;
begin
  Result := '';
  if not DirExists(R) or not DirExists(R+'\bin') or not DirExists(R+'\cfg') or not DirExists(R+'\routes') then
    Result := 'Укажите корневую папку установленной RRS 1.10: внутри bin, cfg и routes.'
  else if not PathHasNoReparse(R) or not PathHasNoReparse(R+'\bin') or not PathHasNoReparse(R+'\cfg') or not PathHasNoReparse(R+'\routes') then
    Result := 'Установка через символические ссылки и junction-папки не поддерживается.'
  else if StockBuildViewerSHA(R) = '' then
    Result := 'Штатные файлы не совпадают с проверенными сборками RRS 1.10 официального релиза. Установка остановлена; файлы игры не изменены.'
  else if FileExists(R+'\RRSNGLauncher.exe') or DirExists(R+'\RRSNGLauncher.exe') or
       DirExists(R+'\rrs-ng-viewer') or FileExists(R+'\rrs-ng-viewer') or not OnlyUiResidue(R+'\rrs-ng-mod') then
    Result := 'В указанной папке уже есть RRS NG. Чтобы не повредить существующие данные, выберите чистую установку или удалите предыдущий мод штатным способом.'
  else if FileExists(R+'\bin\viewer.exe.ng-mod-pending') or DirExists(R+'\bin\viewer.exe.ng-mod-pending') then
    Result := 'Обнаружен временный файл предыдущей установки. Установка остановлена для защиты данных.';
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var S: String;
begin
  Result := True;
  if WizardSilent then Exit;
  if CurPageID = wpSelectDir then begin
    S := ValidateRoot(WizardDirValue);
    if S <> '' then begin
      MsgBox(S, mbError, MB_OK);
      Result := False;
    end;
  end;
end;

function FreeRoute(R: String): Boolean;
begin
  Result := DirExists(R) and PathHasNoReparse(R) and
     not FileExists(R+'\ng_turnouts.json') and not DirExists(R+'\ng_turnouts.json') and
     not DirExists(R+'\ng_turnouts') and not FileExists(R+'\ng_turnouts');
end;

function SourcePolygon(R: String): Boolean;
begin
  Result := False;
  if not FreeRoute(R) then Exit;
  if not VerifyFile(R+'\topology\map\route1.map', '178708ab0a767e5636fade70e78f3af7f7049fd47cecb950eb7788ec9374edc3') then Exit;
  if not VerifyFile(R+'\objects.ref', '33dafdf026702cde76ff9cb3fbb8d403ba6b903650cb9579a983c9d273e7ff9a') then Exit;
  if not VerifyFile(R+'\topology\topology.xml', '9ce9e8c012a640ea2bd0762649664a697b5ba97f1b8be06249025c38a6fc60a0') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_2-4.traj', '10c7b0a66c5a49fe86d881ff568a60bdade4a05f664370ee3d5f26043dcbf33c') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_2-6.traj', 'a7197dbcddeca75d49f1af001e99c332cc719749fa98194b41b4a1bb4791eb4a') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m4-6.traj', '68568b548458f8a13536faebb009fac54b8df8e984837737d6c100755b1e24a5') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_4-m10.traj', 'ce055010df6eaf28a1f8bc641b4e1c72d7d7c13cdb071e923e4af4785ed8f5a7') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_4-10.traj', 'ff5b55b59c4570ec53098697627e5cd692244f20b47d8a73d7edc515a60696cc') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m6-10.traj', '8c40c8444ad206005493fe5fa547ac9897ffc0f8fa112277213a1be83670272a') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_8-46.traj', '4fd47b9c472a90189fb7840567c65a876d582e0997d632397b1e199b97b58d41') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_8-12.traj', '6a292cfa11b373db220d7f4a6315334d589bb1367739a274bd49aa7a519bc334') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_46-m24.traj', 'ff13b3877bbc0c6670ec3b059e96bc72d720d017fd94766489f68347faa23c8e') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_46-p6.traj', '0728db1d1e782d75ba5fb4e95b113365d20a80c1f50d8334d68d176eecccca37') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_50-54.traj', '42bfb290f1a9c2e88d1e79a9dffaabae8b1f75fa7d2eca69953a2492fd1f3e69') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_50-52.traj', 'c2626829d76d95783a62ddb3c8afba258bc03d56bd1059eb6f44e57c2e611c04') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_54-52.traj', '733fc566b29e12aed10ea39b87c3743b68df1d508aa93f4e2394c5d56c94bf66') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_56-60.traj', '4bec209f64bd46bd5ba4203eeaf39cf078bab546a7ad05a694aa9003a538df2f') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_56-58.traj', '8ec74aa986e7e572824408cd8ea94255b58ce7b5a403c0f15923412335558d85') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m54-58.traj', '9e28ec6b645f5ff3ebb8db427f1251c27433d7a07689704eabede70734c9948b') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_60-m60.traj', '8cd88c9cfca4db6d02c9090e33c1ecdfacb9ec8756df047bc0d60aa2f8bf737f') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_60-62.traj', 'bb92131b11773b86c0cb81d560e734dfd8fb0c3d39ec0582f0c38c55205782e3') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_64-62.traj', '4e31b130dc5d17cf8a04ef6e94ef57be03185ec2108fcec53d820b81d559f2bd') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_64-66.traj', 'c842b012d782dff1189833883f5442a9a682237eb60ab4aed45c8645c73005e6') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_pt-66.traj', '1f4fad8986549bd84606793c963981c6c05cb287dbb28917583133ff21b9cf15') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_10-12.traj', '94ee1e09a4eabf559e140da7309c302fb7d7b109610bb9e966cb4ba9afc30bb1') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_14-16.traj', 'ddcc609df8bafdbf82a7e40cdb8703aa624816ba6cd4d12ac97df3fe0b8b7c6e') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_14-18.traj', 'aa299fb693ce63ae16ad0d90569b76d15100bba56d8f2036217898203d76bec7') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m18-18.traj', 'cd47ee52c06f99baa7b6fe451fa2ebbce82e14b1ffad1a66dd9c3295eced387a') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_16-20.traj', '492c90b7798a55dd49540db58dc00c8959b7aa907866674b4f3d6d9113aee7e9') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_16-p3.traj', 'b21d5e53c8af81128611b8652b03ee69a1cc0d0dd5bbfa8314ed5a4daee66e21') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m20-22.traj', 'cdf15d04a361b93ad4a1d42446d6d5b4ec1e33086d19814bb0ed5b03cf4556fd') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_18-22.traj', '3fd4a299f0dd4162b65ee1e3ddbeb9ca7656e9ab764c751d13a8ad8707769091') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_20-p1.traj', '6435408b873962d261926b3310f906da98c81cea36ee6c31db6c17d20868b6c6') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_20-24.traj', '91531b5dd6513c90f0c492abe8aab1209c1e43a449712c89679cb856800febee') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m22-24.traj', 'a9faff5c38ebb43ce9dd7ed711cd8e2410bf2345117c8de4862939ffef1be3c2') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_26-p2.traj', '14603dac70170dd92cd9087dd71de906a9867fd0c6d3dc4e61b166b3d1894a8d') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_26-p4.traj', '09a99b233f613835a2f80f2257385be55dadd7088f1b607f71c99b8b4d13b1b0') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_29-m17.traj', '79d7ab39d56837d16d68ff4654b09c6209657f24afc4190cb7d21421b38cad16') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_29-27.traj', 'a61547dd0d443844325c3a6e5ba4ba27cc573f379aedc871baca74f7e1119f2d') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_p3-27.traj', '5ce23b0258d4d1d381a36a5b666a750977027e45c9bb887525c5b542da9607d4') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_p1-25.traj', 'c785aec57391b33d19fecce3534b6a314a5fd51987fa6a3e5e5552c774419e38') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_27-25.traj', '42005381a0f53253aec850651169493f52ccda456935b80623f1dd03ac97e7a9') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_23-m15.traj', 'ab7c214712fc1de64e378a372d30290fd693f3c737a55f92c7f9988354486039') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_23-21.traj', '73f81630c0af363628902cd05675a253c8e8f4c01a5214aeefe78109461f6b13') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_p2-21.traj', 'c781e16b406f9d94c9ede83f0a0d4b067aa0f2be88faef4aab3c17af18d87540') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_17-p2.traj', '05990960d2214de378d45b1e1fca916f295fdd1b18cd934885e086c1b9a2bbce') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_17-15.traj', 'dfe2fb5c573bdcf0d7590ac9907c7416f291ec55e72a299e03953c1d2da1655b') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m9-15.traj', '07e198e0e50da8728b2f8d1198c7b94db89e64a3f7351b01d44a51e0e61ba8f9') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_13-p1.traj', '77864d8430150042f99eb917a4f141623eaad9605bea245b08a26b35489a75bc') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_13-11.traj', '84e0eb70b18e47f3b5813b5d0aa4b101aa8c929f9dcfe2877cf6e6bfd65dc511') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m7-11.traj', '0adba582f182d32532c925a47e9feb9890f8eae4f3aeaa3d9413fcd361e7d807') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_21-19.traj', 'c2cabc42d24421c6d0bbacae337221922fe10f7af5e57e81af7495a2a633ad46') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_p4-19.traj', '3e29541030cd41ef775e78fef51594df175aa18ae07215f264481a4a077b36d0') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_9-m19.traj', '16f8c624f5ff9b726b8fb83b26a4381201de4f46d90d5eb23a7762f28f130fa5') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_9-7.traj', '1731ece22f2114f9798a6f95c1c4f55644a8fd083cafeaf68d4840a3f8cae4d9') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_p1-7.traj', '8e4031934aeecda355ba2d260b1ff6f11ac2d46c91f6c4bccfcd5af89b21791f') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_3-31.traj', 'b4fe5ece4a5ecf41a2ea60ab2b57d79d9df5ac0d132f4f8d5f15962f85cd9658') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_3-1.traj', 'ef4bdf90be364d8af09e7ed74f5cfdbe622365f806963db53725b3c6cf430333') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m5-1.traj', '22f4d6ee86f9711e654b57cd873763eadc077ea18d4521959cee56a5ee4ab57d') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_31-m1.traj', 'bc28b645996e7f0f9dc4382f096542d92db77f8a57eb3efcfeabec76ea8a8b53') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_31-k.traj', '7bd70d0b58d01051eff50f764bc3fb3a1861389ccedf822853b2ae85f87bc80f') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_7-5.traj', '449fa607e22637a52f413bf5973d35e1d94c7dd4bc7bab505853e38a838d3029') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_p5-5.traj', '8a2ae3a96ac1ac102d177b99a4821dfe51d2b8a1f622555dad6f7edf0485d72e') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_44-p5.traj', 'b973547422bc19b43f5850c39c2c488e9e7428c587f6e551c0007b65ce9377fd') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_44-m40.traj', 'ebaaee9d3c347b1bde379966a0605271b8f9c819273c8ac3b6b3d0bf8f67c41a') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_28-m30.traj', 'c9b6be8f9533533a96486cea5943fdf3c93b51c70a54d0a7a079048160e041cb') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_28-30.traj', '91bba145c5416a27f914e3677ed8a5586dd1c5f897832f95b56fc19e6d822bd1') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_pt-30.traj', '35f3a550734a18c603e2dda7e7576c09ce8aa844aa39c660b2f16ca17072423f') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_40-p9.traj', 'a5e6fe8d25947cbb88fa736788453efdc2c4ee1aa779af2360dd029f7ae52629') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_40-42.traj', '6b02fca365f86a35abfddd80cf1333f760a227f6b17c1494df7d1d4095e33cfd') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m38-42.traj', 'd18c9f4b99ddc81a048fba2c64748ff448cca918eb8e55f95a3d11ca60f80fef') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_38-34.traj', '720845372daba54044795788220dc5d2c32398f6cbc5977ef4cd1d9a4ad9ea3a') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_38-36.traj', 'fb51c9d9f94e0674e09945b145ec3b3532adb767108023dc2f4acce22eae9b5b') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_48-p11.traj', '07c2b8487d5e882c8327fc58303643627133c6c25406f5f452259924bfbdcd7b') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_48-m46.traj', 'b6af58b58ea63af2e696da0ff806745b50b3a766808ef3c49fc39bf21821c0ef') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_32-36.traj', '0c5bf4ff9d5728a90a5779b9bf3f015cb64be974958ab523c3a1f6279bb8ce7a') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_32-34.traj', '4993e18f647ee3f88c4c68c8f3da84bde77c211a358da924789c8ca7ba47c78b') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m23-33.traj', '33599bacff83bce05f8a2c7acd49eff87afb187b41280d815102f0f4d6c964a2') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_65-33.traj', 'a1940b18fa467c6d4d0994348f5a4d92be284d136d5c63c5d3b023b99217952d') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_35-37.traj', 'e944506e115d3c015c4c37440caa5cbdfb630f3993f8f1f29e956c23257b3f5a') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_35-m33.traj', '8fcec4dde1aa60fd47fb9f388d805dc5f603742ea7957a112ea7f8e55c43e570') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_39-37.traj', '9ac0e879405c4d795e960145b5fb29313405b7afc800d271e2b7abad49317877') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_41-m31.traj', 'ef61b7c32f4e6bfc63670bb138c87b25742ecf9c7420829c54f4e2878c7405c3') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_41-39.traj', 'e7c51b190b1622a4bc2208e73b3cff236a5762baa7c4ac83eb4853f1d10767bb') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_p9-39.traj', '064222be96d5196887c58da61fc6255572933341dd6e462f3ecc95e76be1fbc5') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_43-47.traj', '2b82e950b921bf83b1ccd935f452dd7b8f544ec329ec375f577d4aaa94fdc2ba') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_43-45.traj', 'a3104c7feb0adca87b09d89dfc0e6d0da17ba1b4739c9b135bb9ec442f287d60') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m35-45.traj', '56dac78bc199b8e0c3daa1d742c070c5c6af7ca063f8f0dd91dfba9efd81d83d') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_47-p2t.traj', 'b517f75aeccbca79c493bf8e47e4f1a9a6ad130bb8f400bc090f5f5b3b59278a') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_47-49.traj', '234e0abc544bc51f3def0fc9b30e3af3e73762d8db8361ba4c94a2f7bf924a72') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_m37-49.traj', '357647b39bc9b70330ef950d905b57ebbcbd4e04848653c60c3ae147ee2c9d74') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_53-51.traj', '9fbcf10e1b69d7c7fc1aef0d7c361c7bdad385c188b106f1747e246fd1ed2604') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_53-55.traj', '93b4526407ad69260951498527b04ba90bd51d89602ee5fc6feb6ca68e404a5c') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_p2t-51.traj', 'c10b6cdfdcd43b5789deec92989ea2728fe6bca55b26a2ace0e268cfa86ed3b0') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_57-m47.traj', 'e3794d990cb0a5b44ddb665e372cc04d4088fd7bece9d081ca33c99ce37f573a') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_57-55.traj', '56b32b927e429966b2bac87625b396450ffbbe893d6c06384c92d6d73488c7bf') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_59-m51.traj', 'bc59223041a1f5c0c9443e72d6c5c19ab17a99efb2fb25967a9b9844ccf995fb') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_59-m53.traj', 'f45316832e7bd02f86a43f575bc4929321ad29441dd7b934ff6e4cb535583f8e') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_61-p6.traj', '809b4450809953a3948485225c2fd9b2233f9253b6dba29f61962d06437c10d1') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_61-63.traj', '651c4c2b3cd745a8dd189714dec7bfd8abe34b4c00999e2d4735a1bc3edf50a8') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_p7-63.traj', 'd162c695a354dc4d455e86beb3acfac714a9eef16b56f661f59204153ded4bb7') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_p7-65.traj', '8ea9799b17a8939887161f5de1dc822eaddfb71229a23f1b78f0315512edf3c3') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_a_p6-65.traj', '16a8f9fa3ddd2080054c2ab416f122dd570200fa8d532594e9313f74f98ad166') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_2-10.traj', '04808640e8878e786edb573b64c183960057a5f500999bd0b0fced21a4c6b8a6') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_2-4.traj', '7eb007d7d77d7426a9e4c47bef82e2c19dbf5cc58b51c24e1a14b3ab58faeee8') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_m4-4.traj', 'f4ec595124be6e638c6a5026890187ff2dfbc68a64ffbfccf8376599b2726d02') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_6-8.traj', 'a5d68bb6bdcb98796fb870806ab9f684e44d9b54a26b9bff32fd86f0547a5569') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_6-10.traj', '3c994264689d233502ac91804209864dfcae3ba44e6863dc0dd4c7e88431efad') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_8-p1.traj', '15b7dcd65bea0d3fe648541d2b59ea61fd933228c308b8e05024b09086c60f63') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_8-p3.traj', 'a592b4c5c003789c69a24b70a467a97bda86ece7915a9967d8eee946f7554497') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_12-p2.traj', 'd3d0beb2467af5884f6ec78df49272ed7f78aa622c0f5c313ed0aef0896c0790') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_12-p4.traj', '2a92438f9e339d3399e95b76e15bdd3eb7f9f7b5305ef04d2c31eb85d54f4cc8') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_3-m3.traj', 'aa681a7da79d69429992cd2d6c6e3ad78d7ae3dafcdeaa230ef15f58a63a252b') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_3-1.traj', '8175ebc7882db1a22df371e57594265495f83839679bb8ddcffd9650cf39f3a9') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_9-1.traj', '3befdddaae00c23f2acbe2082cbe78c93bbed4ab98dcd1fcc843d16e94cc145d') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_9-5.traj', 'e812baf7254b056787b5f624e0abeacc505071ce7d67ea3bbf6579744184d4cd') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_7-5.traj', '5c820b45dd6c7b6d52e4f516e6fd7ee6fcddb8883af17c3d6307787abe480eb2') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_p2-7.traj', 'e30bfcbf105d84b123240d7f5209371d04f6a48f810c680cf7dc6bccabc101ed') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_p4-7.traj', '093c225076cb6d5a68cf690cbc9e3e9e3120c171b022f97966cc0f4cf41edd34') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_p1-11.traj', 'd277fb7b6cd1f16775d34e43ed359f4466df365b2fcc8132a037d9c1d0df4cb5') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_b_p3-11.traj', 'dc42889f0cd2c7b35f1fdc156f9c46edae982a3231e4d93402cb79ff77f1723b') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_d_2-p1.traj', '46b404eadda50dea4363e9443edf95023987e81954cbf7cbf130b639785d3c36') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_d_2-4.traj', 'f015cdb424776cf5e2a90ed834a8ac26edebd88546060589fc01b74185b60c22') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_d_pt-4.traj', '9f40b5d89118746f2c328ccc3e9b1135ff59a2cb7776abdf421ce3b447b0c028') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_d_3-pt.traj', '1b2bb18053c2c849a8ec35b10efce51c8745ac38164909201c5c0d9a7c328e80') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_d_3-1.traj', '85ab2259bc1db762ed78daa8c6d80f1ac8eef345e86fc2f86cc9892111f807d0') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_d_p1-1.traj', 'e6515e40daffbd04dd4d6c93b52a86057bc7b3c1308183c570efac1862a9347a') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_2-10.traj', '524e4a0e21a725214deda95a28da0f249046da220dea2d2dba35853b3071219a') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_2-4.traj', 'c57dbbbcc7329ec6a9f7f18531e81671cbed7da04381cbc1b71a1e275760ac92') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_m4-4.traj', 'aa77e4a8cad53d4013315683d9fedc1e95cd49060815aa2cfcf942d506949daf') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_6-8.traj', 'cef1fcb1606cb1b8900b8bcd48754ff1dfc3977216de72468758c27e5265fa05') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_6-10.traj', '19714f8fd84e24dd6efb6c6c1604cbf00159dd2ef1cecf1c1f0956a548125649') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_8-p1.traj', '218443f49a4bd26e754d0090cd60b45da8f3e59aabd6d231bf42331107dcc6e6') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_8-p3.traj', '7a9516990f312a7bd3cf3a75b0636d1749970cf5b06e294e751a77d7d748d359') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_12-p2.traj', 'a9df7a3f6ee5830e426953647135d6677382dd32b2fdc3570dfb4299d0f4d92e') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_12-p4.traj', 'd562ec046e832f7c9a71bb0e4801859f1640d92521c15e2fc42f2a1e8c95f0ba') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_3-m3.traj', '241c9d46feaf24700a7afdf309bbd91409636de461e466738868ced52c7bd06e') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_3-1.traj', '37f59c0bb24b59e38d9d6c2c81e34fdf127c97c5e54eba53a0eba0e128931fb6') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_9-1.traj', '42299477ae3c1b647083ad530f9bc7d12168e5de5a874873839811850a3e163b') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_9-5.traj', '84d3b4a318092e59ada4c792e7804c7fa99ffc927152abdde561b683370cf26e') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_7-5.traj', 'c570514c758bbcb96ad66149698dfca3da3fd416e84213e788de8371321c8995') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_p2-7.traj', '0438a24a503bf03955bb7d6a153ca45b7adf61c4497f96c04bb95130d253381d') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_p4-7.traj', '105cee4e204ea9aacb58fdfd57c9e274f9e68c4b39962dad70fca89c4cd1a152') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_p1-11.traj', '921048fbc8916f3c734f58ee3f3916a7b2d4cdbda5535984d427457bbaa0dd66') then Exit;
  if not VerifyFile(R+'\topology\trajectories\track_c_p3-11.traj', '86e710bba05ac97004676156ff964a3b17ebbcde0949f3014aae01ec46b9a51d') then Exit;
  if not VerifyFile(R+'\models\TSM_Jction_1l9_L_Pr.gltf', 'd71a15d868c4cd411d235abd70d7e5f66b3f76b8a805d17142ac80872bd56137') then Exit;
  if not VerifyFile(R+'\models\bin\TSM_Jction_1l9_L_Pr.bin', 'ab91cdc8616764d381f66fc9aeb6b52a469cda98ef1e81014860fdd6a163f84a') then Exit;
  if not VerifyFile(R+'\textures\TBB_Rails.ktx2', '7557dbed5f3fee31dd1e96bde8b4f20e410629ac1b378c5ecb32e02511109e89') then Exit;
  if not VerifyFile(R+'\models\TSM_Jction_1l9_R_Pr.gltf', '20dc3b7702f57398055e9e1f4b65687b9549e9165960507352aedc691ccf91f7') then Exit;
  if not VerifyFile(R+'\models\bin\TSM_Jction_1l9_R_Pr.bin', 'b1dcbe14a42bca48b72ddeee9c0e45d96a55e63deab70582a0ee05fc60362571') then Exit;
  if not VerifyFile(R+'\models\TSM_Jction_1l9_R_Nz.gltf', '565356050439727c6949f10240de92a1cb0ea9fcc203eb01d760e3404303cb22') then Exit;
  if not VerifyFile(R+'\models\bin\TSM_Jction_1l9_R_Nz.bin', '15d7d82e71d0c6542d139c817d093b2f38e23699befe7a62ed226b5ed3de24e9') then Exit;
  if not VerifyFile(R+'\models\TSM_Jction_1l9_L_Nz.gltf', '09e23dff583b03bb42e24604cecd02afc7ecc7d23474af82fa122a59fa9d76b9') then Exit;
  if not VerifyFile(R+'\models\bin\TSM_Jction_1l9_L_Nz.bin', '315d41b78a12229d5fa4f8017c1b8bc8bba5d64c837622b0f6f8d65d4b8dd3b2') then Exit;
  if not VerifyFile(R+'\models\TSM_Jction_1d9_L_Nz.gltf', 'f3f125f39bbb2ad2182d70c84d3ecab5ecbcb8807a673a123d0a07c4bda4c9b0') then Exit;
  if not VerifyFile(R+'\models\bin\TSM_Jction_1d9_L_Nz.bin', '3bcb97b06e19a0c597341564598414acf54ce4e3c3ec66e51a09f4a938354a0d') then Exit;
  if not VerifyFile(R+'\models\TSM_Jction_1d9_R_Pr.gltf', 'bcb2cb478d33d138f7d799edee7635309ee85907de5dcd80aa0fd2f16223f812') then Exit;
  if not VerifyFile(R+'\models\bin\TSM_Jction_1d9_R_Pr.bin', '9dcf83d70cd443e169084ed3340de372b7e0917a1e005643353d6f41560c3e23') then Exit;
  if not VerifyFile(R+'\models\TSM_Jction_1d9_L_Pr.gltf', '1212faf8b85a39f00d18e3b851b7e261499bf47884d501f1aef8616f9f8d958b') then Exit;
  if not VerifyFile(R+'\models\bin\TSM_Jction_1d9_L_Pr.bin', '8038b21934469a309a24b579a587502d369efb9b4cc15f7c76e728bef3e7341e') then Exit;
  if not VerifyFile(R+'\models\TSM_Jction_1d9_R_Nz.gltf', '8c2aa352993b19d62234aa0d3324dfdb5ff67c1b1953054880077443b96789d4') then Exit;
  if not VerifyFile(R+'\models\bin\TSM_Jction_1d9_R_Nz.bin', '014faa727a7d8a73e4fdd6decfe5bf0c85e6e29484d1df5586c1349de896658e') then Exit;
  if not VerifyFile(R+'\models\TSM_Jction_1l11_R_Pr.gltf', 'fdea2397fa2ffd18a65c1db847d4896702888cf2af68ed797b54efed3a1504d5') then Exit;
  if not VerifyFile(R+'\models\bin\TSM_Jction_1l11_R_Pr.bin', '26d32e81103bc00cedb4c0304f694033970a5f927c221b004b772fbcfe92ba15') then Exit;
  if not VerifyFile(R+'\models\TSM_Jction_1l11_R_Nz.gltf', '078e5d69493aa875127a173a755baa3bc6e620f2a81fa58a6202d22a7e948849') then Exit;
  if not VerifyFile(R+'\models\bin\TSM_Jction_1l11_R_Nz.bin', '46c91eb1f76e3bc200db614b116a791b133eb8303c08e6bd6860bef9eb0f6af7') then Exit;
  if not VerifyFile(R+'\models\TSM_Jction_1l11_L_Pr.gltf', '0f89fc1bdfeba725e796d1b088d633dd7f67c0de183fa8157b3fb2f8051d6aed') then Exit;
  if not VerifyFile(R+'\models\bin\TSM_Jction_1l11_L_Pr.bin', 'c2c8849725173c82fb18a48ba4fddfe030e45a086ef5688c25f30393785a684c') then Exit;
  Result := True;
end;

procedure PrepareRostov(R: String);
var Route, H, Args: String; E: Integer;
begin
  RostovVerified := False;
  if not WizardIsTaskSelected('rostovturnouts') then Exit;
  Route := R+'\routes\rostovskij_uzel';
  if not DirExists(Route) or not PathHasNoReparse(Route) then begin
    Log('Rostov option skipped: route missing or reparse path.');
    if not WizardSilent then MsgBox('Ростовский узел не найден в выбранной установке RRS. Основной мод будет установлен без дополнительной анимации Ростова.',mbInformation,MB_OK);
    Exit;
  end;
  try
    ExtractTemporaryFile('RostovPatch.exe');
    ExtractTemporaryFile('gate.tsv');
    ExtractTemporaryFile('objects.patch');
    ExtractTemporaryFile('map.patch');
    ExtractTemporaryFile('assets.tsv');
  except
    Log('Rostov option skipped: attachment extraction error.');
    if not WizardSilent then MsgBox('Не удалось подготовить проверку Ростовского узла. Основной мод будет установлен без его изменений.',mbError,MB_OK);
    Exit;
  end;
  H := ExpandConstant('{tmp}\RostovPatch.exe');
  if not VerifyFile(H,RostovHelperSHA) then Exit;
  Args := 'check "'+Route+'" "'+ExpandConstant('{tmp}')+'"';
  if not Exec(H,Args,R,SW_HIDE,ewWaitUntilTerminated,E) then E := 2;
  RostovVerified := E = 0;
  Log('Rostov option preflight: exit '+IntToStr(E));
  if not RostovVerified and not WizardSilent then MsgBox('Ростовский узел не совпал с проверенной исходной версией, либо уже содержит анимацию/доработки. Маршрут не будет изменён; основной мод установится штатно.',mbInformation,MB_OK);
end;

function NeedRostov: Boolean;
begin
  Result := RostovVerified;
end;

procedure ApplyRostov(R: String);
var Route, H, Stage, Backup, Args: String; E: Integer;
begin
  if not RostovVerified then Exit;
  Route := R+'\routes\rostovskij_uzel';
  H := R+'\rrs-ng-mod\install\RostovPatch.exe';
  Stage := R+'\rrs-ng-mod\install\rostov-stage';
  Backup := R+'\rrs-ng-mod\backup\rostov';
  if not VerifyFile(H,RostovHelperSHA) then E := 2
  else begin
    Args := 'apply "'+Route+'" "'+Stage+'" "'+Backup+'"';
    if not Exec(H,Args,R,SW_HIDE,ewWaitUntilTerminated,E) then E := 2;
  end;
  Log('Rostov option apply: exit '+IntToStr(E));
  if E = 0 then begin
    Log('Rostov animated turnouts installed; original map/ref backed up and unchanged topology verified.');
    Exit;
  end;
  if E = 3 then begin
    MsgBox('Критическая ошибка при изменении Ростовского узла. Не запускайте этот маршрут до восстановления; резервная копия сохранена в rrs-ng-mod\backup\rostov. Основной Viewer установлен.',mbError,MB_OK);
    Exit;
  end;
  if not WizardSilent then MsgBox('Установка дополнительных стрелок Ростова пропущена: маршрут не изменён или исходные файлы восстановлены. Основной мод установлен.',mbInformation,MB_OK);
end;

procedure RestoreRostov(R: String);
var Route, H, Stage, Backup, Args: String; E: Integer;
begin
  Backup := R+'\rrs-ng-mod\backup\rostov';
  if not DirExists(Backup) then Exit;
  Route := R+'\routes\rostovskij_uzel';
  H := R+'\rrs-ng-mod\install\RostovPatch.exe';
  Stage := R+'\rrs-ng-mod\install\rostov-stage';
  if not VerifyFile(H,RostovHelperSHA) then RaiseException('Не удалось проверить компонент восстановления Ростова; исходная копия сохранена.');
  Args := 'restore "'+Route+'" "'+Stage+'" "'+Backup+'"';
  if not Exec(H,Args,R,SW_HIDE,ewWaitUntilTerminated,E) then E := 2;
  Log('Rostov option restore: exit '+IntToStr(E));
  if E = 0 then Exit;
  if E = 1 then begin
    MsgBox('Ростовский узел изменён после установки мода. Его файлы и резервная копия сохранены, чтобы не потерять ваши доработки.',mbInformation,MB_OK);
    Exit;
  end;
  RaiseException('Не удалось безопасно восстановить файлы Ростовского узла. Удаление остановлено; резервная копия сохранена в rrs-ng-mod\backup\rostov.');
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  R, P: String;
begin
  Result := ValidateRoot(ExpandConstant('{app}'));
  if Result <> '' then Exit;
  StockViewerSHA := StockBuildViewerSHA(ExpandConstant('{app}'));
  if StockViewerSHA = '' then begin Result := 'Штатная сборка не распознана.'; Exit; end;
  Log('Verified stock Viewer SHA: '+StockViewerSHA);
  try
    ExtractTemporaryFile('RRSNGViewerProxy.exe');
  except
    Result := 'Не удалось извлечь проверочный компонент установщика.';
    Exit;
  end;
  Result := RunningError(ExpandConstant('{app}'), ExpandConstant('{tmp}\RRSNGViewerProxy.exe'));
  if Result <> '' then Exit;
  PolygonVariant := 0;
  KtxVerified := False;
  ChecksDone := False;
  if WizardIsTaskSelected('stockturnouts') then begin
    R := ExpandConstant('{app}\routes');
    P := R+'\experimental-polygon_v2.0';
    if SourcePolygon(P) then PolygonVariant := 1;
  end;
  PrepareRostov(ExpandConstant('{app}'));
  ChecksDone := True;
  Log('NG route decision: exact 1.10 polygon verified = '+IntToStr(PolygonVariant));
end;

function NeedSourcePolygon: Boolean;
begin
  Result := ChecksDone and (PolygonVariant = 1);
end;

function SwapViewer(R, Source, SHA: String): Boolean;
var P, Target: String;
begin
  Result := False;
  Target := R+'\bin\viewer.exe';
  P := R+'\bin\viewer.exe.ng-mod-pending';
  if not PathHasNoReparse(R+'\bin') then Exit;
  if not VerifyFile(Source, SHA) then Exit;
  if FileExists(P) or DirExists(P) then Exit;
  if not FileCopy(Source, P, True) then Exit;
  try
    if not VerifyFile(P, SHA) then Exit;
    if not NativeMoveFileEx(P, Target, $1 or $8) then Exit;
    Result := VerifyFile(Target, SHA);
  finally
    if FileExists(P) then DeleteFile(P);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var R, Backup, H, S: String;
begin
  if CurStep <> ssPostInstall then Exit;
  R := ExpandConstant('{app}');
  H := R+'\rrs-ng-mod\install\RRSNGViewerProxy.exe';
  S := RunningError(R,H);
  if S <> '' then RaiseException(S);
  if (StockViewerSHA = '') or (StockBuildViewerSHA(R) <> StockViewerSHA) then
    RaiseException('Штатный Viewer изменился во время установки. Мод не активирован.');
  if not PathHasNoReparse(R+'\rrs-ng-mod') then RaiseException('Обнаружена неподдерживаемая ссылка.');
  Backup := R+'\rrs-ng-mod\backup\viewer.exe';
  if FileExists(Backup) or DirExists(Backup) or DirExists(ExtractFileDir(Backup)) then
    RaiseException('Резервная папка уже существует; мод не активирован.');
  if not ForceDirectories(ExtractFileDir(Backup)) then RaiseException('Не удалось создать резервную копию.');
  if not FileCopy(R+'\bin\viewer.exe', Backup, True) or not VerifyFile(Backup,StockViewerSHA) then
    RaiseException('Не удалось создать и проверить резервную копию штатного Viewer. Мод не активирован.');
  if not SwapViewer(R,H,ProxySHA) then
    RaiseException('Не удалось активировать мод. Штатный Viewer сохранён в rrs-ng-mod\backup\viewer.exe.');
  Log('NG Mod active: stock launcher and simulator untouched; original Viewer saved and SHA verified.');
  ApplyRostov(R);
end;

function InitializeUninstall(): Boolean;
var R, S, H, B: String;
begin
  R := ExpandConstant('{app}');
  H := R+'\rrs-ng-mod\install\RRSNGViewerProxy.exe';
  S := RunningError(R,H);
  B := R+'\rrs-ng-mod\backup\viewer.exe';
  StockViewerSHA := KnownViewerSHA(B);
  if (S = '') and (VerifyFile(R+'\bin\viewer.exe', ProxySHA) or not FileExists(R+'\bin\viewer.exe')) and not VerifyFile(B,StockViewerSHA) then
    S := 'Резервная копия штатного Viewer отсутствует или изменена. Удаление остановлено: восстановите оригинальный Viewer RRS 1.10.';
  Result := S = '';
  if not Result then MsgBox(S,mbError,MB_OK);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var R, B, H, S, V: String;
begin
  if CurUninstallStep <> usUninstall then Exit;
  R := ExpandConstant('{app}');
  H := R+'\rrs-ng-mod\install\RRSNGViewerProxy.exe';
  B := R+'\rrs-ng-mod\backup\viewer.exe';
  V := R+'\bin\viewer.exe';
  StockViewerSHA := KnownViewerSHA(B);
  S := RunningError(R,H);
  if S <> '' then RaiseException(S);
  RestoreRostov(R);
  if VerifyFile(V,ProxySHA) or not FileExists(V) then begin
    if not SwapViewer(R,B,StockViewerSHA) then RaiseException('Не удалось восстановить штатный Viewer. Удаление остановлено, резервная копия сохранена.');
    Log('NG Mod deactivated: stock Viewer restored and SHA verified.');
  end else if not VerifyFile(V,StockViewerSHA) then begin
    Log('Viewer changed externally; leaving current Viewer and original backup unchanged.');
    MsgBox('Viewer был изменён после установки мода (например, обновлением игры). Новый файл сохранён. Резервная копия прежней версии остаётся в rrs-ng-mod\backup.',mbInformation,MB_OK);
    Exit;
  end;
  if VerifyFile(V,StockViewerSHA) and VerifyFile(B,StockViewerSHA) then begin
    DeleteFile(B);
    RemoveDir(ExtractFileDir(B));
  end;
end;
