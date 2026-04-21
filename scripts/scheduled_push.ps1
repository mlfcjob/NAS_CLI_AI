$ErrorActionPreference = "Continue"
$repoPath = "E:\src\NAS_client"
$logDir = Join-Path $repoPath "logs"
if (!(Test-Path $logDir)) {
    New-Item -ItemType Directory -Path $logDir | Out-Null
}
$LogPath = Join-Path $logDir "scheduled_push.log"

try {
    Set-Location -Path $repoPath
    "[$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')] Starting scheduled push..." | Out-File -FilePath $LogPath -Encoding utf8 -Append
    git push -u origin master *>> $LogPath
    "[$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')] Push command finished with exit code $LASTEXITCODE" | Out-File -FilePath $LogPath -Encoding utf8 -Append
    exit $LASTEXITCODE
}
catch {
    "[$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')] Error: $($_.Exception.Message)" | Out-File -FilePath $LogPath -Encoding utf8 -Append
    exit 1
}
