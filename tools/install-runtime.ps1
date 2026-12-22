param(
	[string]$PythonInstaller = ""
)

$ErrorActionPreference = "Stop"
$app = Split-Path -Parent $MyInvocation.MyCommand.Path
$log = Join-Path $app "install-runtime.log"

function Write-Log([string]$text) {
	$line = "{0} {1}" -f (Get-Date -Format "yyyy-MM-dd HH:mm:ss"), $text
	Add-Content -Path $log -Value $line -Encoding UTF8
}

function Test-Python([string]$exe, [string[]]$prefix) {
	if (-not $exe -or -not (Test-Path $exe)) {
		return $false
	}
	if ($exe -match "WindowsApps") {
		return $false
	}
	try {
		& $exe @prefix -c "import sys; raise SystemExit(0 if sys.version_info >= (3, 10) else 1)" | Out-Null
		return $LASTEXITCODE -eq 0
	} catch {
		return $false
	}
}

function Find-Python {
	$py = Get-Command py -ErrorAction SilentlyContinue
	if ($py) {
		foreach ($ver in @("-3.12", "-3.11", "-3.10", "-3")) {
			if (Test-Python $py.Source @($ver)) {
				return @{ Exe = $py.Source; Prefix = @($ver) }
			}
		}
	}
	$python = Get-Command python -ErrorAction SilentlyContinue
	if ($python -and (Test-Python $python.Source @())) {
		return @{ Exe = $python.Source; Prefix = @() }
	}
	$roots = @(
		(Join-Path $env:LOCALAPPDATA "Programs\Python"),
		$env:ProgramFiles
	)
	foreach ($root in $roots) {
		if (-not $root -or -not (Test-Path $root)) {
			continue
		}
		$dirs = Get-ChildItem -Path $root -Directory -Filter "Python3*" -ErrorAction SilentlyContinue | Sort-Object Name -Descending
		foreach ($dir in $dirs) {
			$exe = Join-Path $dir.FullName "python.exe"
			if (Test-Python $exe @()) {
				return @{ Exe = $exe; Prefix = @() }
			}
		}
	}
	return $null
}

Write-Log "Installatie van de Python-omgeving gestart."
$found = Find-Python
if (-not $found) {
	if (-not $PythonInstaller -or -not (Test-Path $PythonInstaller)) {
		Write-Log "Python 3.10 of nieuwer ontbreekt, en het installatiebestand is niet gevonden."
		exit 1
	}
	Write-Log "Python 3.12 wordt geinstalleerd."
	$setup = Start-Process -FilePath $PythonInstaller -ArgumentList @(
		"/quiet",
		"InstallAllUsers=0",
		"PrependPath=1",
		"Include_launcher=1",
		"InstallLauncherAllUsers=0",
		"Include_pip=1",
		"Include_test=0",
		"SimpleInstall=1"
	) -Wait -PassThru
	Write-Log ("Python-installatie eindigde met code {0}." -f $setup.ExitCode)
	if ($setup.ExitCode -ne 0) {
		exit 1
	}
	$found = Find-Python
}
if (-not $found) {
	Write-Log "Python 3.10 of nieuwer is na de installatie nog niet gevonden."
	exit 1
}

$exe = $found.Exe
$prefix = $found.Prefix
Write-Log ("Python gevonden: {0} {1}" -f $exe, ($prefix -join " "))
$requirements = Join-Path $app "framesnede\requirements.txt"
$wheels = Join-Path $app "wheels"
$pipArgs = @("-m", "pip", "install", "-r", $requirements)
if (Test-Path $wheels) {
	$offline = & $exe @prefix @($pipArgs + @("--no-index", "--find-links", $wheels)) 2>&1
	Write-Log ($offline | Out-String)
	if ($LASTEXITCODE -eq 0) {
		Write-Log "Bibliotheken zijn uit de meegeleverde pakketten geinstalleerd."
		exit 0
	}
	Write-Log "Offline installatie lukte niet. Online installatie volgt."
}
$online = & $exe @prefix @pipArgs 2>&1
Write-Log ($online | Out-String)
if ($LASTEXITCODE -ne 0) {
	Write-Log "De bibliotheken konden niet geinstalleerd worden."
	exit 2
}
Write-Log "Bibliotheken zijn geinstalleerd."
exit 0
