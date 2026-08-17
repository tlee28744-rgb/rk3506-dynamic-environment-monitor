param(
    [string]$Port = 'COM3',
    [int]$Baud = 115200,
    [int]$Seconds = 6
)

$ErrorActionPreference = 'Stop'

function Get-Crc8([byte[]]$Data) {
    [int]$crc = 0
    foreach ($value in $Data) {
        $crc = $crc -bxor $value
        for ($bit = 0; $bit -lt 8; $bit++) {
            if (($crc -band 0x80) -ne 0) { $crc = (($crc -shl 1) -bxor 0x07) -band 0xFF }
            else { $crc = ($crc -shl 1) -band 0xFF }
        }
    }
    return [byte]$crc
}

function Get-Crc16([byte[]]$Data) {
    [int]$crc = 0xFFFF
    foreach ($value in $Data) {
        $crc = $crc -bxor (([int]$value) -shl 8)
        for ($bit = 0; $bit -lt 8; $bit++) {
            if (($crc -band 0x8000) -ne 0) { $crc = (($crc -shl 1) -bxor 0x1021) -band 0xFFFF }
            else { $crc = ($crc -shl 1) -band 0xFFFF }
        }
    }
    return $crc
}

$serial = [System.IO.Ports.SerialPort]::new($Port, $Baud, 'None', 8, 'One')
$serial.Handshake = 'None'
$serial.ReadTimeout = 50
$serial.WriteTimeout = 500
$buffer = [System.Collections.Generic.List[byte]]::new()
$deviceFrames = 0
$environmentFrames = 0
$controlAck = $false
$backlightObserved = $false

try {
    $serial.Open()
    Write-Host "Opened $Port at $Baud"
    [byte[]]$command = 0x55,0xAA,0x01,0x01,0x00,0x00,0x00,0x82
    $serial.Write($command, 0, $command.Length)
    Write-Host 'Sent backlight mock command'
    $deadline = [DateTime]::UtcNow.AddSeconds($Seconds)
    while ([DateTime]::UtcNow -lt $deadline) {
        while ($serial.BytesToRead -gt 0) { $buffer.Add([byte]$serial.ReadByte()) }
        $progress = $true
        while ($progress) {
            $progress = $false
            $waitingForFrame = $false
            for ($index = 0; $index + 1 -lt $buffer.Count; $index++) {
                $h0 = $buffer[$index]; $h1 = $buffer[$index + 1]
                if (($h0 -eq 0xAA -and $h1 -eq 0xBB) -or
                    ($h0 -eq 0xEE -and $h1 -eq 0xFF) -or
                    ($h0 -eq 0xAA -and $h1 -eq 0x55)) {
                    if ($index -gt 0) { $buffer.RemoveRange(0, $index) }
                    $size = if ($h1 -eq 0x55) { 8 } else { 48 }
                    if ($buffer.Count -lt $size) { $waitingForFrame = $true; break }
                    [byte[]]$frame = $buffer.GetRange(0, $size).ToArray()
                    $buffer.RemoveRange(0, $size)
                    $progress = $true
                    if ($size -eq 8) {
                        if ((Get-Crc8 $frame[0..6]) -eq $frame[7] -and $frame[2] -eq 1 -and $frame[3] -eq 1) {
                            $controlAck = $true; Write-Host 'Received valid control ACK'
                        }
                    } else {
                        $received = (([int]$frame[46]) -shl 8) -bor ([int]$frame[47])
                        $calculated = Get-Crc16 $frame[0..45]
                        if ($calculated -ne $received) {
                            $hex = ($frame | ForEach-Object { $_.ToString('X2') }) -join ''
                            throw "CRC16 mismatch calculated=$('{0:X4}' -f $calculated) received=$('{0:X4}' -f $received) frame=$hex"
                        }
                        $sequence = (([int]$frame[4]) -shl 24) -bor (([int]$frame[5]) -shl 16) -bor (([int]$frame[6]) -shl 8) -bor ([int]$frame[7])
                        if ($frame[2] -eq 1) {
                            $deviceFrames++
                            if ($frame[23] -eq 1) { $backlightObserved = $true }
                            [byte[]]$ack = 0xAA,0x55,0x01,0x01,0x00,0x00,0x00,0x69
                            $serial.Write($ack, 0, $ack.Length)
                            Write-Host "Device frame seq=$sequence backlight=$($frame[23]) ACK sent"
                        } else {
                            $environmentFrames++
                            Write-Host "Environment frame seq=$sequence"
                        }
                    }
                    break
                }
            }
            if (!$progress -and !$waitingForFrame -and $buffer.Count -gt 1) {
                $buffer.RemoveAt(0)
                $progress = $true
            }
        }
        Start-Sleep -Milliseconds 20
    }
} finally {
    if ($serial.IsOpen) { $serial.Close() }
}

if (!$controlAck -or !$backlightObserved -or $deviceFrames -lt 2 -or $environmentFrames -lt 1) {
    throw "Hardware serial test failed: controlAck=$controlAck backlight=$backlightObserved device=$deviceFrames environment=$environmentFrames"
}
Write-Host "hardware_serial_e2e: PASS device=$deviceFrames environment=$environmentFrames"
