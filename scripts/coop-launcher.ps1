param([string]$BuildDirectory)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'launcher-diagnostics.ps1')
. (Join-Path $PSScriptRoot 'launcher-status.ps1')
. (Join-Path $PSScriptRoot 'launcher-game.ps1')
. (Join-Path $PSScriptRoot 'launcher-files.ps1')
trap {
    [void](Write-CoopFailureReport -Root $root -Failure $_ -Kind 'launcher-unhandled')
    break
}
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[Windows.Forms.Application]::EnableVisualStyles()
$settingsPath=Join-Path $root 'work/launcher-settings.json'
$crashDirectory=Join-Path $root 'work/crashlogs'
$script:sessionProcess=$null
$script:runDirectory=$null
$background=[Drawing.ColorTranslator]::FromHtml('#111214')
$surface=[Drawing.ColorTranslator]::FromHtml('#242529')
$muted=[Drawing.ColorTranslator]::FromHtml('#b9b9bd')
$accent=[Drawing.ColorTranslator]::FromHtml('#962b39')

function New-Text([string]$text) {
    $label=New-Object Windows.Forms.Label
    $label.Text=$text;$label.AutoSize=$true;$label.ForeColor=[Drawing.Color]::White
    $label.BackColor=[Drawing.Color]::Transparent
    $label.Margin=New-Object Windows.Forms.Padding(0,8,0,5)
    return $label
}
function Style-Input($control) {
    $control.Dock='Fill';$control.BackColor=$surface;$control.ForeColor=[Drawing.Color]::White
    $control.Margin=New-Object Windows.Forms.Padding(0,0,0,8)
}
function Show-Problem([string]$message) {
    $status.Text=$message;$status.ForeColor=[Drawing.ColorTranslator]::FromHtml('#ffa8ad')
}
function Get-SessionProblemText([string]$Code) {
    switch($Code) {
        'session_busy' {'Mafia II или другая кооп-сессия уже запускается. Закрой игру обычным выходом и дождись завершения сессии в другом лаунчере.'}
        'session_lock_failed' {'Не удалось подготовить защиту запуска. Открой журнал запуска; повторную игру не запускали.'}
        'invalid_request' {'Не удалось прочитать параметры запуска. Укажи роль, IP и папку игры заново.'}
        'path_too_long' {'Путь к preview слишком длинный. Распакуй полный архив в короткую папку, например C:\MafiaCoop.'}
        'host_address_unavailable' {'IP хоста больше не назначен этому ПК. Проверь Radmin и выбери свой текущий адрес.'}
        'unsupported_game' {'EXE игры не совпал с поддерживаемой Mafia II Classic. Файлы игры не заменялись.'}
        'package_changed' {'Файлы preview отсутствуют или изменены. Распакуй полный архив заново в отдельную папку.'}
        'profile_preparation_failed' {'Не удалось подготовить отдельное контрольное сохранение. Подробности в журнале запуска.'}
        'original_profile_changed' {'Обнаружены изменения исходного профиля. Сохрани журналы и резервные копии перед следующим запуском; автоматического восстановления не было.'}
        'game_launch_or_exit_failed' {'Игра не запустилась или завершилась с ошибкой. Открой журнал запуска и крашлоги.'}
        'report_failed' {'Итоговую проверку сессии завершить не удалось. Открой журнал; успешное завершение пока не подтверждено.'}
        default {'Сессия завершилась с ошибкой. Подробная причина сохранена в журнале запуска и крашлогах.'}
    }
}
function Get-BuildDirectory {
    if($BuildDirectory){return $BuildDirectory}
    $manifest=Join-Path $root 'visual-preview-manifest.json'
    if(Test-Path -LiteralPath $manifest) {
        $data=Get-Content -LiteralPath $manifest -Raw -Encoding UTF8 | ConvertFrom-Json
        if(!$data.build_directory){throw 'В архиве отсутствует каталог сборки. Распакуй полный preview заново.'}
        return [string]$data.build_directory
    }
    throw 'Открой лаунчер из полного архива preview. В исходниках каталог сборки нужно указать явно.'
}
function Get-HostAddresses {
    $addresses=@()
    foreach($adapter in [Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) {
        if($adapter.OperationalStatus -ne 'Up'){continue}
        foreach($entry in $adapter.GetIPProperties().UnicastAddresses) {
            if($entry.Address.AddressFamily -ne [Net.Sockets.AddressFamily]::InterNetwork -or
               [Net.IPAddress]::IsLoopback($entry.Address)){continue}
            $addresses += [pscustomobject]@{ip=$entry.Address.IPAddressToString;
                priority=[int]($adapter.Name -notmatch 'Radmin' -and $adapter.Description -notmatch 'Radmin')}
        }
    }
    return @($addresses | Sort-Object priority,ip | Select-Object -ExpandProperty ip -Unique)
}

$form=New-Object Windows.Forms.Form
$form.Text='Mafia II Coop — подключение'
$form.ClientSize=New-Object Drawing.Size(700,740)
$form.MinimumSize=New-Object Drawing.Size(690,680)
$form.StartPosition='CenterScreen';$form.BackColor=$background
$form.ForeColor=[Drawing.Color]::White
$form.Font=New-Object Drawing.Font('Segoe UI',10)
$form.AutoScaleMode='Dpi'
$exeIcon=Join-Path $root 'MafiaII-Coop.exe'
if(Test-Path -LiteralPath $exeIcon){try {$form.Icon=[Drawing.Icon]::ExtractAssociatedIcon($exeIcon)} catch {}}
$form.add_Paint({
    param($sender,$paint)
    $bounds=$sender.ClientRectangle
    if($bounds.Width -lt 1 -or $bounds.Height -lt 1){return}
    $shade=New-Object Drawing.Drawing2D.LinearGradientBrush($bounds,
        [Drawing.Color]::FromArgb(37,38,42),$background,125.0)
    $rule=New-Object Drawing.Pen([Drawing.Color]::FromArgb(66,67,72),1)
    $red=New-Object Drawing.SolidBrush($accent)
    try {
        $paint.Graphics.FillRectangle($shade,$bounds)
        $paint.Graphics.FillRectangle($red,0,0,5,$bounds.Height)
        $paint.Graphics.DrawRectangle($rule,15,15,$bounds.Width-31,$bounds.Height-31)
        $paint.Graphics.DrawLine($rule,34,114,$bounds.Width-35,114)
        # Restrained geometric lines rather than borrowed Mafia II assets.
        for($n=0;$n -lt 5;$n++){
            $x=$bounds.Width-110+$n*15
            $paint.Graphics.DrawLine($rule,$x,22,$bounds.Width-22,110-$n*15)
        }
    } finally {$shade.Dispose();$rule.Dispose();$red.Dispose()}
})

$layout=New-Object Windows.Forms.TableLayoutPanel
$layout.Dock='Fill';$layout.AutoScroll=$true
$layout.BackColor=[Drawing.Color]::Transparent
$layout.Padding=New-Object Windows.Forms.Padding(34,24,34,24)
$layout.ColumnCount=1;$layout.RowCount=12
for($i=0;$i -lt 11;$i++){[void]$layout.RowStyles.Add((New-Object Windows.Forms.RowStyle('AutoSize')))}
[void]$layout.RowStyles.Add((New-Object Windows.Forms.RowStyle('Percent',100)))
$form.Controls.Add($layout)
$title=New-Text 'MAFIA II'
$title.Font=New-Object Drawing.Font('Georgia',30,[Drawing.FontStyle]::Bold)
$layout.Controls.Add($title,0,0)
$subtitle=New-Text 'COOPERATIVE  /  ПОДКЛЮЧЕНИЕ'
$subtitle.Font=New-Object Drawing.Font('Segoe UI Semibold',10)
$subtitle.Margin=New-Object Windows.Forms.Padding(0,0,0,24)
$subtitle.ForeColor=$muted;$layout.Controls.Add($subtitle,0,1)

$grid=New-Object Windows.Forms.TableLayoutPanel
$grid.Dock='Top';$grid.AutoSize=$true;$grid.ColumnCount=2;$grid.RowCount=3
$grid.BackColor=[Drawing.Color]::Transparent
[void]$grid.ColumnStyles.Add((New-Object Windows.Forms.ColumnStyle('Absolute',165)))
[void]$grid.ColumnStyles.Add((New-Object Windows.Forms.ColumnStyle('Percent',100)))
$role=New-Object Windows.Forms.ComboBox
$role.DropDownStyle='DropDownList';[void]$role.Items.Add('Хост — создать сессию');[void]$role.Items.Add('Гость — подключиться')
$role.FlatStyle='Flat'
Style-Input $role
$address=New-Object Windows.Forms.ComboBox
$address.DropDownStyle='DropDown';Style-Input $address
$address.FlatStyle='Flat'
$addressLabel=New-Text 'IP хоста в Radmin'
$pathRow=New-Object Windows.Forms.TableLayoutPanel
$pathRow.Dock='Fill';$pathRow.AutoSize=$true;$pathRow.ColumnCount=3
$pathRow.BackColor=[Drawing.Color]::Transparent
[void]$pathRow.ColumnStyles.Add((New-Object Windows.Forms.ColumnStyle('Percent',100)))
[void]$pathRow.ColumnStyles.Add((New-Object Windows.Forms.ColumnStyle('Absolute',42)))
[void]$pathRow.ColumnStyles.Add((New-Object Windows.Forms.ColumnStyle('Absolute',76)))
$gamePath=New-Object Windows.Forms.TextBox
$gamePath.Text='C:\Games\Mafia II Classic';Style-Input $gamePath
$browse=New-Object Windows.Forms.Button
$browse.Text='…';$browse.Dock='Fill';$browse.FlatStyle='Flat';$browse.BackColor=$surface
$browse.AccessibleName='Выбрать папку Mafia II Classic'
$findGame=New-Object Windows.Forms.Button
$findGame.Text='Найти';$findGame.Dock='Fill';$findGame.FlatStyle='Flat';$findGame.BackColor=$surface
$findGame.AccessibleName='Найти установленную Mafia II Classic'
$pathRow.Controls.Add($gamePath,0,0);$pathRow.Controls.Add($browse,1,0)
$pathRow.Controls.Add($findGame,2,0)
$grid.Controls.Add((New-Text 'Твоя роль'),0,0);$grid.Controls.Add($role,1,0)
$grid.Controls.Add($addressLabel,0,1);$grid.Controls.Add($address,1,1)
$grid.Controls.Add((New-Text 'Папка игры'),0,2);$grid.Controls.Add($pathRow,1,2)
$layout.Controls.Add($grid,0,2)
$help=New-Text ''
$help.MaximumSize=New-Object Drawing.Size(620,0);$help.ForeColor=$muted
$layout.Controls.Add($help,0,3)
$scope=New-Text 'В игре оба выбирают «Продолжить». Используется контрольное сохранение. Сохранение хоста не переносится; задания в игре гостя не меняются. Совместный бой пока не поддерживается.'
$scope.MaximumSize=New-Object Drawing.Size(620,0);$scope.ForeColor=$muted
$layout.Controls.Add($scope,0,4)
$joePreview=New-Object Windows.Forms.CheckBox
$joePreview.AutoSize=$true;$joePreview.Checked=$false
$joeLocalPreview=New-Object Windows.Forms.CheckBox
$joeLocalPreview.AutoSize=$true;$joeLocalPreview.Checked=$false
$joeLocalPreview.Text='Показывать статус цели «Отправляйтесь к Джо» на этом ПК'
$joeLocalPreview.AccessibleName=$joeLocalPreview.Text
$joeOptions=New-Object Windows.Forms.FlowLayoutPanel
$joeOptions.FlowDirection='TopDown';$joeOptions.AutoSize=$true;$joeOptions.WrapContents=$false
$joeOptions.BackColor=[Drawing.Color]::Transparent
$joeOptions.Controls.Add($joeLocalPreview);$joeOptions.Controls.Add($joePreview)
$layout.Controls.Add($joeOptions,0,5)
$start=New-Object Windows.Forms.Button
$start.Dock='Fill';$start.Height=46;$start.FlatStyle='Flat';$start.BackColor=$accent
$start.FlatAppearance.BorderSize=0
$start.FlatAppearance.MouseOverBackColor=[Drawing.ColorTranslator]::FromHtml('#b63b4b')
$start.FlatAppearance.MouseDownBackColor=[Drawing.ColorTranslator]::FromHtml('#6d1924')
$start.Font=New-Object Drawing.Font('Segoe UI Semibold',11)
$start.Cursor=[Windows.Forms.Cursors]::Hand
$start.Margin=New-Object Windows.Forms.Padding(0,15,0,8)
$layout.Controls.Add($start,0,6)
$status=New-Text 'Выбери роль и укажи IP хоста из Radmin VPN.'
$status.MaximumSize=New-Object Drawing.Size(620,0);$status.ForeColor=$muted
$layout.Controls.Add($status,0,7)
$joeLocal=New-Text ''
$joeLocal.MaximumSize=New-Object Drawing.Size(620,0);$joeLocal.Visible=$false
$layout.Controls.Add($joeLocal,0,8)
$logButtons=New-Object Windows.Forms.FlowLayoutPanel
$logButtons.Dock='Fill';$logButtons.AutoSize=$true;$logButtons.WrapContents=$true
$logButtons.BackColor=[Drawing.Color]::Transparent
$logs=New-Object Windows.Forms.Button
$logs.Text='Папка журнала запуска';$logs.AutoSize=$true;$logs.FlatStyle='Flat'
$logs.BackColor=$surface;$logs.Enabled=$false
$crashes=New-Object Windows.Forms.Button
$crashes.Text='Крашлоги';$crashes.AutoSize=$true;$crashes.FlatStyle='Flat'
$crashes.BackColor=$surface;$crashes.AccessibleName='Открыть папку крашлогов'
foreach($button in @($browse,$findGame,$logs,$crashes)) {
    $button.FlatAppearance.BorderColor=[Drawing.ColorTranslator]::FromHtml('#55565b')
    $button.FlatAppearance.MouseOverBackColor=[Drawing.Color]::Black
    $button.Cursor=[Windows.Forms.Cursors]::Hand
}
$logButtons.Controls.Add($logs);$logButtons.Controls.Add($crashes)
$layout.Controls.Add($logButtons,0,9)
$closeNote=New-Text 'Закрытие лаунчера не завершает игру. Его можно открыть снова для просмотра статуса. Из Mafia II выходи обычным способом.'
$closeNote.ForeColor=$muted;$closeNote.MaximumSize=New-Object Drawing.Size(620,0)
$layout.Controls.Add($closeNote,0,10)

$saved=$null
try {if(Test-Path -LiteralPath $settingsPath){$saved=Read-CoopRunJson $settingsPath}} catch {$saved=$null}
$script:hostAddress='';$script:guestAddress=''
if($saved -and $saved.schema -eq 1) {
    if($saved.game_directory){$gamePath.Text=[string]$saved.game_directory}
    if($saved.role -eq 'guest'){$script:guestAddress=[string]$saved.address}
    else {$script:hostAddress=[string]$saved.address}
}
$script:previousRole=-1
$role.add_SelectedIndexChanged({
    if($script:previousRole -eq 0){$script:hostAddress=$address.Text}
    elseif($script:previousRole -eq 1){$script:guestAddress=$address.Text}
    $address.Items.Clear()
    if($role.SelectedIndex -eq 0) {
        foreach($ip in @(Get-HostAddresses)){[void]$address.Items.Add($ip)}
        $address.Text=$script:hostAddress
        if(!$address.Text -and $address.Items.Count){$address.SelectedIndex=0}
        $addressLabel.Text='Твой IP в Radmin'
        $help.Text='Ты хост: выбери свой IP из Radmin и передай его другу. Друг вводит этот же адрес у себя. Оба должны быть в одной сети Radmin.'
        $start.Text='Создать сессию и запустить игру'
    } else {
        $address.Text=$script:guestAddress;$addressLabel.Text='IP друга-хоста'
        $help.Text='Ты гость: введи IP друга из Radmin. Можно открыть игру до хоста. Подключение автоматическое, когда хост появится в сети.'
        $start.Text='Подключиться и запустить игру'
    }
    Set-CoopJoePreviewRole $joePreview ($role.SelectedIndex -eq 0)
    $script:previousRole=$role.SelectedIndex
})
$role.SelectedIndex=if($saved -and $saved.role -eq 'guest'){1}else{0}
$browse.add_Click({
    $picker=New-Object Windows.Forms.FolderBrowserDialog
    $picker.Description='Выбери папку Mafia II Classic, внутри которой находится pc\mafia2.exe'
    $picker.ShowNewFolderButton=$false
    try {if($picker.ShowDialog($form) -eq 'OK'){
        $resolved=Resolve-CoopGameDirectory $picker.SelectedPath
        if($resolved){$gamePath.Text=$resolved}else{Show-Problem 'Здесь нет Mafia II Classic. Выбери её папку или папку pc.'}
    }} finally {$picker.Dispose()}
})
$findGame.add_Click({
    try {
        $findGame.Enabled=$false
        $found=@(Find-CoopGameDirectories)
        if(!$found.Count){Show-Problem 'В стандартных папках и библиотеках Steam игра не найдена. Укажи путь вручную через «…».';return}
        # Prefer the audited executable when several installations exist.
        $compatible=@($found | Where-Object {
            (Get-FileHash -LiteralPath (Join-Path $_ 'pc/mafia2.exe')).Hash.ToLowerInvariant() -eq
            '16c79a3be483e582719e43d7b451e887e89414be81ca7ecfc0536dd8185e6c2f'
        })
        if(!$compatible.Count){Show-Problem 'Найдена Mafia II, но EXE не совпал с поддерживаемой версией Classic. Файлы игры не менялись.';return}
        $gamePath.Text=$compatible[0];$status.ForeColor=$muted
        $status.Text='Совместимая Mafia II Classic найдена. Выбери роль и IP хоста.'
    } catch {Show-Problem ('Не удалось найти игру: '+$_.Exception.Message)}
    finally {$findGame.Enabled=$true}
})
$logs.add_Click({if($script:runDirectory){Start-Process explorer.exe -ArgumentList ('"'+$script:runDirectory+'"')}})
$crashes.add_Click({
    try {
        New-Item -ItemType Directory -Path $crashDirectory -Force | Out-Null
        Start-Process explorer.exe -ArgumentList ('"'+$crashDirectory+'"')
    } catch {Show-Problem ('Не удалось открыть крашлоги: '+$_.Exception.Message)}
})
$timer=New-Object Windows.Forms.Timer
$timer.Interval=600
$start.add_Click({
    try {
        if($script:sessionProcess -and !$script:sessionProcess.HasExited){return}
        $ip=$null;$ipText=$address.Text.Trim()
        if($ipText -notmatch '^(0|[1-9]\d{0,2})(\.(0|[1-9]\d{0,2})){3}$' -or
           ![Net.IPAddress]::TryParse($ipText,[ref]$ip) -or $ip.AddressFamily -ne [Net.Sockets.AddressFamily]::InterNetwork) {
            throw 'Введи IPv4 хоста из Radmin, например 26.123.45.67.'
        }
        $octets=$ip.GetAddressBytes()
        if($octets[0] -eq 0 -or $octets[0] -ge 224){throw 'Нужен обычный IPv4-адрес хоста.'}
        if($role.SelectedIndex -eq 0 -and @(Get-HostAddresses) -notcontains $ipText) {
            throw 'Этот IP не принадлежит твоему ПК. Для хоста выбери свой адрес из Radmin.'
        }
        if($role.SelectedIndex -eq 1 -and
            ([Net.IPAddress]::IsLoopback($ip) -or @(Get-HostAddresses) -contains $ipText)) {
            throw 'Ты указал IP своего ПК. Для гостя нужен IP друга-хоста из Radmin.'
        }
        $directory=Resolve-CoopGameDirectory $gamePath.Text
        if(!$directory) {
            throw 'Не найдена pc\mafia2.exe. Укажи корень Mafia II Classic, папку pc или путь к mafia2.exe.'
        }
        if((Get-FileHash -LiteralPath (Join-Path $directory 'pc/mafia2.exe')).Hash.ToLowerInvariant() -ne
            '16c79a3be483e582719e43d7b451e887e89414be81ca7ecfc0536dd8185e6c2f') {
            throw 'EXE этой игры не совпал с поддерживаемой версией Mafia II Classic. Игра не запущена.'
        }
        $gamePath.Text=$directory
        $build=Get-BuildDirectory
        foreach($file in @('probe_launcher.exe','coop_observer.dll')) {
            if(!(Test-Path -LiteralPath (Join-Path (Join-Path $root $build) $file) -PathType Leaf)) {
                throw 'В этой папке нет собранного мода. Нужен полный архив preview, а не только исходники GitHub.'
            }
        }
        if(Get-Process mafia2 -ErrorAction SilentlyContinue){throw 'Сначала выйди из уже открытой Mafia II обычным способом.'}
        $roleName=if($role.SelectedIndex -eq 0){'host'}else{'guest'}
        $stamp=(Get-Date -Format 'yyyyMMdd-HHmmss-fff')+'-'+[Guid]::NewGuid().ToString('N').Substring(0,8)
        $script:runDirectory=Join-Path $root "work/launcher-runs/$stamp"
        New-Item -ItemType Directory -Path $script:runDirectory -Force | Out-Null
        $request=@{schema=1;role=$roleName;address=$ipText;
            game_directory=$directory;build_directory=$build;local_joe_preview=[bool]$joeLocalPreview.Checked;host_joe_spectator=[bool]$joePreview.Checked}
        $requestPath=Join-Path $script:runDirectory 'request.json'
        # The worker must see a complete request. Remembering preferences is
        # optional: a locked settings file must not prevent a valid session.
        Write-CoopRunJson $requestPath $request
        try {Write-CoopRunJson $settingsPath $request}
        catch {[void](Write-CoopFailureReport -Root $root -Failure $_ -Kind 'launcher-settings-save' -SessionDirectory $script:runDirectory)}
        $powerShell=Join-Path $env:SystemRoot 'System32/WindowsPowerShell/v1.0/powershell.exe'
        $info=New-Object Diagnostics.ProcessStartInfo
        $info.FileName=$powerShell;$info.UseShellExecute=$false;$info.CreateNoWindow=$true
        $info.WorkingDirectory=$root
        $info.Arguments='-NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "'+(Join-Path $PSScriptRoot 'launcher-session.ps1')+'" -RequestPath "'+$requestPath+'"'
        $info.EnvironmentVariables['PSModulePath']=(Join-Path $env:SystemRoot 'System32/WindowsPowerShell/v1.0/Modules')+';'+(Join-Path $env:ProgramFiles 'WindowsPowerShell/Modules')
        $script:sessionProcess=[Diagnostics.Process]::Start($info)
        try {Save-CoopActiveRun -Root $root -RunDirectory $script:runDirectory -Process $script:sessionProcess}
        catch {[void](Write-CoopFailureReport -Root $root -Failure $_ -Kind 'launcher-active-reference' -SessionDirectory $script:runDirectory)}
        $script:liveState=New-CoopLiveState
        $script:statusReadFailures=0;$script:statusWarningLogged=$false
        foreach($control in @($start,$role,$address,$gamePath,$browse,$findGame,$joeLocalPreview,$joePreview)){$control.Enabled=$false}
        $logs.Enabled=$true;$status.ForeColor=$muted
        $status.Text='Запуск мода… В игре пропусти интро двумя Escape и выбери «Продолжить». Сам запуск ещё не подтверждает соединение с другом.'
        $timer.Start()
    } catch {
        [void](Write-CoopFailureReport -Root $root -Failure $_ -Kind 'launcher-validation-or-start' -SessionDirectory $script:runDirectory)
        Show-Problem $_.Exception.Message
    }
})
$timer.add_Tick({
    $joeLocal.Visible=$false
    if(!$script:sessionProcess){return}
    if(!$script:sessionProcess.HasExited) {
            try {
                Read-CoopLiveState -Root $root -RunDirectory $script:runDirectory -State $script:liveState
                $phase=''
                $phasePath=Join-Path $script:runDirectory 'session-state.json'
                if(Test-Path -LiteralPath $phasePath) {
                    $progress=Read-CoopRunJson $phasePath
                    if($progress.schema -ne 1){throw 'Unexpected session progress format'}
                    $phase=[string]$progress.phase
                }
                $liveCode=Get-CoopLiveCode $script:liveState
                if($phase -in @('verifying_profile','verifying_result')) {$liveCode='verifying'}
                elseif($liveCode -eq 'starting' -and $phase -in @('preparing','preparing_profile','acquiring_session')) {$liveCode='preparing'}
                $status.Text=switch($liveCode) {
                    'reading_log' {'Читаем свежие события текущей сессии…'}
                    'preparing' {'Проверяем файлы preview и готовим отдельное контрольное сохранение…'}
                    'verifying' {'Игра завершилась. Проверяем исходные сейвы и освобождение аватара…'}
                    'waiting_guest' {if($script:liveState.loaded){'Хост открыт. Можешь играть, пока ждёшь друга.'}else{'Хост открыт — ожидаем друга. В игре выбери «Продолжить».'}}
                    'connecting' {'Подключаемся к хосту. В игре выбери «Продолжить».'}
                    'connected_loading' {'Связь установлена. Загрузи игру через «Продолжить».'}
                    'waiting_host' {'Хост пока не отвечает. Проверь IP и Radmin VPN. Повторяем подключение.'}
                    'host_closed' {'Хост завершил сессию. Подключимся снова, если он вернётся.'}
                    'host_busy' {'У хоста уже есть гость. Ждём свободное место.'}
                    'guest_left' {'Гость отключился. Можешь играть дальше, хост открыт для подключения.'}
                    'loading_checkpoint' {'Загружается локальная контрольная точка. Дождись появления героя.'}
                    'start_failed' {'Не удалось запустить сеть на этом ПК. Проверь Radmin VPN и выбранный IP. Если ты хост, проверь, свободен ли UDP-порт 28960. Подробности в журнале запуска.'}
                    'build_unreadable' {'Не удалось проверить мод. Распакуй полный ZIP в новую папку.'}
                    'waiting_scene' {'Связь есть — ожидаем активную сцену второго игрока рядом с тобой.'}
                    'avatar_visible' {'Сетевой аватар создан. Можно проверять движение вместе с другом.'}
                    'paused' {'Игра на паузе или неактивна. Вернись в игру — аватар восстановится.'}
                    'reconnecting' {'Связи с другом нет. Гость переподключается автоматически.'}
                    'refused' {'Подключение отклонено. Распакуйте один и тот же ZIP и сверьте версию игры.'}
                    'scene_ended' {'Сцена перезапущена. Чтобы снова видеть сетевые аватары, заново запустите preview у обоих игроков.'}
                    'stopped' {'Сетевой модуль завершён. Ожидаем обычного выхода игры.'}
                    default {'Запуск мода… Пропусти интро двумя Escape и выбери «Продолжить».'}
                }
                if($script:liveState.scene_ended -and $liveCode -in @('host_closed','guest_left','reconnecting','waiting_host','host_busy')) {
                    $status.Text+=' После повтора сцены для сетевых аватаров нужен новый запуск preview у обоих.'
                }
                if(($joePreview.Checked -or $joeLocalPreview.Checked) -and $liveCode -in @('waiting_guest','waiting_scene','avatar_visible')) {
                    # On clock failure hide only the optional observations, never the connection status.
                    $nowMs=try {Get-CoopObservationUptime} catch {$null}
                    if($null -ne $nowMs) {
                        $labels=@{active='активна';done='выполнена';failed='провалена'}
                        $localCode=if($joeLocalPreview.Checked -or ($joePreview.Checked -and $role.SelectedIndex -eq 0)){Get-CoopLocalJoeCode $script:liveState $nowMs}
                        $hostCode=if($joePreview.Checked){Get-CoopHostJoeCode $script:liveState $nowMs}
                        $lines=@(
                            if($localCode){"На этом ПК цель «Отправляйтесь к Джо» $($labels[$localCode])."}
                            if($hostCode){"У хоста цель «Отправляйтесь к Джо» $($labels[$hostCode]). Это сообщение не меняет задание у гостя."}
                            elseif($localCode){'Прогресс второго игрока не подтверждён.'}
                        )
                        if($lines.Count){$joeLocal.Text=$lines -join [Environment]::NewLine;$joeLocal.Visible=$true}
                    }
                }
                $script:statusReadFailures=0;$status.ForeColor=$muted
            } catch {
                $script:statusReadFailures++
                if($script:statusReadFailures -ge 3) {
                    $status.Text='Статус временно недоступен. Повторяем чтение; игру не закрываем.'
                    if(!$script:statusWarningLogged) {
                        $script:statusWarningLogged=$true
                        [void](Write-CoopFailureReport -Root $root -Failure $_ -Kind 'launcher-status-read' -SessionDirectory $script:runDirectory)
                    }
                }
            }
        return
    }
    $timer.Stop()
    try {
        $resultPath=Join-Path $script:runDirectory 'result.json'
        if(!(Test-Path -LiteralPath $resultPath)){
            if(Get-Process mafia2 -ErrorAction SilentlyContinue) {
                throw 'Процесс запуска завершился без отчёта, но Mafia II ещё открыта. Выйди из игры обычным способом перед новой сессией.'
            }
            throw 'Процесс запуска завершился без отчёта. Открой папку журнала.'
        }
        $result=Read-CoopRunJson $resultPath
        if($result.schema -ne 1){throw 'Некорректный формат результата. Открой журнал запуска.'}
        if($result.status -ne 'finished' -or $script:sessionProcess.ExitCode -ne 0) {
            throw (Get-SessionProblemText ([string]$result.code))
        }
        $status.ForeColor=$muted
        if($result.child_exit_code -ne 0 -or $result.launcher_exit -ne 0 -or
            $null -eq $result.original_profile_changed_files -or $result.original_profile_changed_files -ne 0) {
            throw 'Нет подтверждения корректного выхода и сохранности профиля. Открой журнал запуска.'
        }
        $status.Text=if($result.avatar_created) {
            'Игра закрыта без ошибок, исходные сейвы не изменены. Отчёт сессии сохранён.'
        } else {'Игра закрыта без ошибок, исходные сейвы не изменены. Показ аватара в этой сессии не подтверждён.'}
    } catch {
        [void](Write-CoopFailureReport -Root $root -Failure $_ -Kind 'launcher-session-result' -SessionDirectory $script:runDirectory)
        Show-Problem $_.Exception.Message
    }
    finally {
        $script:sessionProcess.Dispose();$script:sessionProcess=$null
        $joePreview.Checked=$false;$joeLocalPreview.Checked=$false
        foreach($control in @($start,$role,$address,$gamePath,$browse,$findGame,$joeLocalPreview,$joePreview)){$control.Enabled=$true}
    }
})
try {
    # Reopening this preview observes its existing worker; it never starts a
    # replacement process or attaches to an arbitrary Mafia process.
    $active=Open-CoopActiveRun $root
    if($active) {
        $script:sessionProcess=$active.process;$script:runDirectory=$active.directory
        $role.SelectedIndex=if($active.request.role -eq 'guest'){1}else{0}
        $joe=Get-CoopJoeSelection $active.request
        $joeLocalPreview.Checked=$joe.local;$joePreview.Checked=$joe.peer
        $address.Text=[string]$active.request.address;$gamePath.Text=[string]$active.request.game_directory
        $script:liveState=New-CoopLiveState
        $script:statusReadFailures=0;$script:statusWarningLogged=$false
        foreach($control in @($start,$role,$address,$gamePath,$browse,$findGame,$joeLocalPreview,$joePreview)){$control.Enabled=$false}
        $logs.Enabled=$true;$status.Text='Восстановлено наблюдение за текущей сессией. Новая игра не запускается.'
        $timer.Start()
    }
} catch {
    [void](Write-CoopFailureReport -Root $root -Failure $_ -Kind 'launcher-reattach' -SessionDirectory $script:runDirectory)
    Show-Problem 'Не удалось восстановить статус прежней сессии. Если Mafia II ещё открыта, выйди из неё обычным способом перед новым запуском.'
}
try {[void]$form.ShowDialog()}
finally {
    $timer.Stop();$timer.Dispose()
    # Dispose only our process handle; never terminate the worker or game.
    if($script:sessionProcess){$script:sessionProcess.Dispose()}
    $form.Dispose()
}
