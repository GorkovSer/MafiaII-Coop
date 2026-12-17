$ErrorActionPreference='Stop'
. (Join-Path (Split-Path $PSScriptRoot -Parent) 'scripts/launcher-files.ps1')
# Same paths as the real request reader, isolated-wrapper plan and private INI
# writer, without requiring a game executable or granting any network access.
foreach($role in @('host','guest')){
    foreach($case in @(@('{}',0,0),@('{"local_joe_preview":true}',1,0),
            @('{"local_joe_preview":false,"host_joe_spectator":false}',0,0),
            @('{"host_joe_spectator":true}',0,1),@('{"local_joe_preview":true,"host_joe_spectator":true}',1,1))){
        $chosen=Get-CoopJoeSelection ($case[0] | ConvertFrom-Json)
        if($chosen.local -ne [bool]$case[1] -or $chosen.peer -ne [bool]$case[2]){throw 'Wrong request interpretation'}
        $argsMap=Get-CoopJoeLaunchArguments $chosen.local $chosen.peer
        $ini=Get-CoopSessionNetworkIni $role '127.0.0.1' 28960 $true 'classic-alley-mvp-v1' 'fixed' ([bool]$argsMap.EnableHostJoeSpectator)
        $legacy="[network]`r`nrole=$role`r`naddress=127.0.0.1`r`nport=28960`r`nvisual_only=1`r`nscene_key=ec6e92dec445ab34e84bff915aecc8e4c2a086fc8083d7a4b1b28d58a268d163`r`navatar_interpolation=fixed`r`n"
        $suffix=if($case[2]){"host_joe_spectator=1`r`n"}else{''}
        if($ini -cne ($legacy+$suffix)){throw 'Incomplete or unexpectedly changed wire options'}
        if($case[1] -or $case[2]){
            if($argsMap.QuestObservationKey -ne 2 -or $argsMap.QuestObservationName -cne '0251010003' -or $argsMap.QuestObservationSamples -ne 1200){throw 'Missing known bounded evidence'}
        }elseif($argsMap.Count){throw 'Implicit observer from ordinary request'}
    }
}
foreach($request in @('{"host_joe_spectator":"true"}','{"host_joe_spectator":1}','{"host_joe_spectator":null}','{"local_joe_preview":"false"}')){
    $ok=$false;try {$null=Get-CoopJoeSelection ($request | ConvertFrom-Json)} catch {$ok=$true};if(!$ok){throw 'Nonboolean network/local consent accepted'}
}
Write-Output 'PASS actual request -> isolated Joe options -> exact INI; per role, old local-only requests cannot share'
