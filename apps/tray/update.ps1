# Embedded in Ladd.exe. The launcher supplies the tray PID, never a download URL.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
# Use Windows PowerShell's own modules even when launched from PowerShell 7.
$env:PSModulePath = $PSHOME + '\Modules'

function Get-LaddPlan($release, [version]$current, $root) {
    $tag = $release.tag_name
    if ($release.draft -or $release.prerelease -or $tag -cnotmatch '^v[0-9]+\.[0-9]+\.[0-9]+\z') {
        throw 'Unexpected release'
    }
    if ([version]$tag.Substring(1) -le $current) { return }
    foreach ($name in 'Ladd.exe','LaddSettings.exe','LaddMeter.exe') {
        $path = [IO.Path]::Combine($root,$name)
        if (![IO.File]::Exists($path)) { continue }
        $asset = @($release.assets | Where-Object name -CEQ $name)
        $url = 'https://github.com/glemdal/Ladd/releases/download/' + $tag + '/' + $name
        if ($asset.Count -ne 1 -or $asset[0].browser_download_url -cne $url -or
            $asset[0].digest -notmatch '^sha256:[a-f0-9]{64}\z' -or
            ([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint)) {
            throw 'Unexpected file'
        }
        [pscustomobject]@{Name=$name; Path=$path; Url=$url; Digest=$asset[0].digest}
    }
}

function Install-LaddFiles($plan,$stage) {
    $done = @()
    try {
        foreach ($app in $plan) {
            $file = [IO.Path]::Combine($stage,$app.Name)
            if ('sha256:' + (Get-FileHash -LiteralPath $file).Hash -ne $app.Digest) {
                throw 'Download did not match GitHub'
            }
            [IO.File]::Replace($file,$app.Path,($file+'.old'))
            $done += $app
        }
    } catch {
        foreach ($app in $done) {
            [IO.File]::Replace([IO.Path]::Combine($stage,$app.Name+'.old'),$app.Path,([IO.Path]::Combine($stage,$app.Name+'.failed')))
        }
        throw
    }
}

function Invoke-LaddUpdate {
    $tray = Get-Process -Id $trayId
    $exe = $tray.Path
    $root = [IO.Path]::GetDirectoryName($exe)
    if ([IO.Path]::GetFileName($exe) -ine 'Ladd.exe') { throw 'Unexpected app name' }
    $version = [Diagnostics.FileVersionInfo]::GetVersionInfo($exe).FileVersion
    $release = Invoke-RestMethod 'https://api.github.com/repos/glemdal/Ladd/releases/latest' -TimeoutSec 15
    $plan = @(Get-LaddPlan $release $version $root)
    if (!$plan.Count) { exit 0 }
    Add-Type -AssemblyName System.Windows.Forms
    $prompt = 'Install Ladd ' + $release.tag_name + ' from GitHub and restart Ladd?' +
        [Environment]::NewLine + [Environment]::NewLine + ($plan.Name -join ', ') +
        [Environment]::NewLine + 'Close Settings and Meter first.'
    if ([Windows.Forms.MessageBox]::Show($prompt,'Ladd','YesNo','Question','Button2') -ne 'Yes') { exit 2 }
    $stage = [IO.Path]::Combine($root,'.ladd-'+[guid]::NewGuid())
    $ready = [Threading.EventWaitHandle]::OpenExisting('Local\LaddUpdate'+$trayId)
    $stopped = $false
    $installed = $false
    try {
        [void][IO.Directory]::CreateDirectory($stage)
        foreach ($app in $plan) {
            $file = [IO.Path]::Combine($stage,$app.Name)
            Invoke-WebRequest -UseBasicParsing -Uri $app.Url -OutFile $file -TimeoutSec 45
            if ('sha256:' + (Get-FileHash -LiteralPath $file).Hash -ne $app.Digest) { throw 'Bad digest' }
            if ($app.Name -ne 'Ladd.exe') {
                $lock = [IO.File]::Open($app.Path,'Open','ReadWrite','None')
                $lock.Dispose()
            }
        }
        if ($tray.HasExited) { throw 'Tray exited' }
        [void]$ready.Set()
        if (!$tray.WaitForExit(10000)) { throw 'Tray still running' }
        $stopped = $true
        Install-LaddFiles $plan $stage
        $installed = $true
    } catch {
        if (!$stopped) { exit 3 }
        [void][Windows.Forms.MessageBox]::Show('Update failed. Check the files in '+$stage,'Ladd')
    } finally {
        if ($stopped) { Start-Process -FilePath $exe -WorkingDirectory $root }
        if ($installed -or !$stopped) {
            foreach ($app in $plan) {
                $file = [IO.Path]::Combine($stage,$app.Name)
                Remove-Item -LiteralPath $file,($file+'.old') -ErrorAction Ignore
            }
            if ([IO.Directory]::Exists($stage)) { [IO.Directory]::Delete($stage) }
        }
    }
}
Invoke-LaddUpdate
