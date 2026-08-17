param([string]$Port = 'COM3', [int]$Baud = 115200)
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

function Send-Control($Serial, [byte]$Function, [byte]$Value) {
    [byte[]]$body = 0x55,0xAA,$Function,$Value,0,0,0
    [byte[]]$frame = $body + (Get-Crc8 $body)
    $Serial.DiscardInBuffer()
    $Serial.Write($frame, 0, $frame.Length)
    $deadline = [DateTime]::UtcNow.AddSeconds(1.5)
    $received = [System.Collections.Generic.List[byte]]::new()
    while ([DateTime]::UtcNow -lt $deadline) {
        while ($Serial.BytesToRead -gt 0) { $received.Add([byte]$Serial.ReadByte()) }
        for ($index = 0; $index + 7 -lt $received.Count; $index++) {
            if ($received[$index] -eq 0xAA -and $received[$index + 1] -eq 0x55 -and
                $received[$index + 2] -eq $Function) {
                [byte[]]$ack = $received.GetRange($index, 8).ToArray()
                if ((Get-Crc8 $ack[0..6]) -ne $ack[7]) { throw 'Control ACK CRC8 failed.' }
                if ($ack[3] -ne 1) { throw "Hardware command failed: function=$Function value=$Value" }
                Write-Host "ACK function=0x$($Function.ToString('X2')) value=$Value success"
                return
            }
        }
        Start-Sleep -Milliseconds 20
    }
    throw "Control ACK timeout: function=$Function value=$Value"
}

$serial = [System.IO.Ports.SerialPort]::new($Port, $Baud, 'None', 8, 'One')
$serial.Handshake = 'None'
$serial.ReadTimeout = 50
$serial.WriteTimeout = 500
try {
    $serial.Open()
    Send-Control $serial 2 1
    Start-Sleep -Milliseconds 500
    Send-Control $serial 2 3
    Start-Sleep -Milliseconds 500
    Send-Control $serial 3 1
    Start-Sleep -Milliseconds 500
    Send-Control $serial 3 0
    Send-Control $serial 1 0
    Start-Sleep -Milliseconds 500
    Send-Control $serial 1 1
    Send-Control $serial 2 5
} finally {
    if ($serial.IsOpen) { $serial.Close() }
}
Write-Host 'real_hardware_test: PASS; final backlight=100%, buzzer=off'
