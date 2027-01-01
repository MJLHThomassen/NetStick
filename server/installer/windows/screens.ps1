Add-Type -AssemblyName System.Windows.Forms, System.Drawing
function Save-Screen($name, $area) {
  $image = [Drawing.Bitmap]::new($area.Width, $area.Height)
  [Drawing.Graphics]::FromImage($image).CopyFromScreen($area.Location, [Drawing.Point]::Empty, $area.Size)
  $stream = [IO.MemoryStream]::new(); $image.Save($stream, [Drawing.Imaging.ImageFormat]::Png)
  $text = [Convert]::ToBase64String($stream.ToArray())
  for ($i = 0; $i -lt $text.Length; $i += 4000) { "IMG $name " + $text.Substring($i, [Math]::Min(4000, $text.Length - $i)) }
}
$assembly = [Reflection.Assembly]::LoadFile('C:\Program Files\NetStick\NetStick.exe')
$tray = [Activator]::CreateInstance($assembly.GetType('TrayIcon'))
$menu = $tray.GetType().GetField('menu', 'Instance,NonPublic').GetValue($tray)
foreach ($running in $true, $false) {
  $tray.Show($running); $menu.Show(300, 200)
  1..10 | ForEach-Object { [Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 50 }
  Save-Screen "menu-$running" ([Drawing.Rectangle]::new(280, 180, $menu.Width + 40, $menu.Height + 40))
  $menu.Close()
}
