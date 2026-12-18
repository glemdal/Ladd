$dir=Join-Path ([IO.Path]::GetTempPath()) ('Ladd test '+[guid]::NewGuid())
$stage=Join-Path $dir 'stage'
[void][IO.Directory]::CreateDirectory($stage)
function Check($ok){ if(!$ok){ throw 'Update assertion failed' } }
try {
    $assets=foreach($name in 'Ladd.exe','LaddMeter.exe','LaddSettings.exe'){
        $file=Join-Path $stage $name
        [IO.File]::WriteAllText($file,'new')
        @{name=$name;browser_download_url='https://github.com/glemdal/Ladd/releases/download/v1.10.0/'+$name;
          digest='sha256:'+(Get-FileHash $file).Hash}
    }
    $release=@{tag_name='v1.10.0';assets=$assets}
    $tray=Join-Path $dir 'Ladd.exe'
    [IO.File]::WriteAllText($tray,'old')
    Check (@(Get-LaddPlan $release '1.10.0' $dir).Count -eq 0)
    Check (@(Get-LaddPlan $release '2.0.0' $dir).Count -eq 0)
    Check (@(Get-LaddPlan $release '1.9.9' $dir).Count -eq 1)
    $shared=[IO.MemoryMappedFiles.MemoryMappedFile]::CreateNew(('LaddTest'+[guid]::NewGuid()),24)
    $view=$shared.CreateViewAccessor()
    $trayProcess=Get-Process -Id $PID
    $view.Write(4,[int]-1)
    $single=@(Get-LaddPlan $release '1.9.9' $dir)
    Check (!(Request-LaddInstall $view $trayProcess $release $single))
    Check ($view.ReadInt32(20) -eq 0)
    $assets[0].digest='wrong'
    $failed=$false
    try { Get-LaddPlan $release '1.0.0' $dir } catch { $failed=$true }
    Check $failed
    $assets[0].digest=$assets[1].digest
    foreach($asset in $assets){[IO.File]::WriteAllText((Join-Path $dir $asset.name),'old')}
    $plan=@(Get-LaddPlan $release '1.0.0' $dir)
    Check ($plan.Count -eq 3)
    $view.Write(4,[int]1)
    Check (Request-LaddInstall $view $trayProcess $release $plan)
    Check ($view.ReadInt32(0) -eq 1 -and $view.ReadInt32(20) -eq 3)
    Check ($view.ReadInt32(8) -eq 1 -and $view.ReadInt32(12) -eq 10 -and $view.ReadInt32(16) -eq 0)
    $view.Write(4,[int]-1)
    Check (!(Wait-LaddDecision $view $trayProcess 2))
    $view.Write(4,[int]2)
    Check (Wait-LaddDecision $view $trayProcess 2)
    $view.Dispose()
    $shared.Dispose()
    foreach($case in 'locked','bad hash','success'){
        foreach($app in $plan){[IO.File]::WriteAllText((Join-Path $stage $app.Name),'new')}
        if($case -eq 'bad hash'){[IO.File]::WriteAllText((Join-Path $stage 'LaddMeter.exe'),'bad')}
        if($case -eq 'locked'){$lock=[IO.File]::Open($plan[1].Path,'Open','Read','None')}
        $failed=$false
        try { Install-LaddFiles $plan $stage } catch { $failed=$true; Write-Host $_ }
        if($case -eq 'locked'){$lock.Dispose()}
        Check ($failed -eq ($case -ne 'success'))
        foreach($app in $plan){
            $expected=if($failed){'old'}else{'new'}
            Check ([IO.File]::ReadAllText($app.Path) -eq $expected)
        }
    }
} finally {
    [IO.Directory]::Delete($dir,$true)
}
