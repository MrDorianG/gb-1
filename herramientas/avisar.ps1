# Notificación de Windows. No toma el teclado ni hay que cerrarla.
param([string]$Titulo, [string]$Texto)
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
$n = New-Object System.Windows.Forms.NotifyIcon
$n.Icon = [System.Drawing.SystemIcons]::Information
$n.Visible = $true
$n.ShowBalloonTip(10000, $Titulo, $Texto, 'Info')
Start-Sleep -Seconds 6	# si se saca antes, el aviso no llega a verse
$n.Dispose()
