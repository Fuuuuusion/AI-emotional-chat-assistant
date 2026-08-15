# 调试用：打印 AI 流式帧的原始内容与解析结果
$ErrorActionPreference = "Stop"
$server = Start-Process -FilePath (Join-Path $PSScriptRoot "..\build\ChatServer.exe") `
    -WorkingDirectory (Join-Path $PSScriptRoot "..") -WindowStyle Hidden -PassThru
Start-Sleep -Milliseconds 800

function Read-Exact($stream, [int]$count) {
    $buf = New-Object byte[] $count
    $read = 0
    while ($read -lt $count) {
        $n = $stream.Read($buf, $read, $count - $read)
        if ($n -le 0) { throw "closed" }
        $read += $n
    }
    return ,$buf
}
function Read-Frame($stream) {
    $h = Read-Exact $stream 4
    $len = ([int]$h[0] * 16777216) + ([int]$h[1] * 65536) +
           ([int]$h[2] * 256) + [int]$h[3]
    $prefix = ("{0:X2} {1:X2} {2:X2} {3:X2}" -f $h[0], $h[1], $h[2], $h[3])
    $data = Read-Exact $stream $len
    return [pscustomobject]@{
        Prefix = $prefix
        Len = $len
        Text = [System.Text.Encoding]::UTF8.GetString($data)
    }
}

$c = [System.Net.Sockets.TcpClient]::new()
$c.Connect("127.0.0.1", 8899)
$s = $c.GetStream()
$s.ReadTimeout = 5000
$bytes = [System.Text.Encoding]::UTF8.GetBytes('{"type":"login","from":"探针","msgId":"p1"}')
$hdr = [byte[]]@(0,0,0,[byte]$bytes.Length)
$s.Write($hdr,0,4); $s.Write($bytes,0,$bytes.Length); $s.Flush()
$null = Read-Frame $s

$json = '{"type":"ai_chat","from":"探针","msgId":"ai1","payload":{"messages":[{"role":"user","content":"你好"}]}}'
$bytes = [System.Text.Encoding]::UTF8.GetBytes($json)
$hdr = [byte[]]@([byte](([int]$bytes.Length -shr 24) -band 0xFF),[byte](([int]$bytes.Length -shr 16) -band 0xFF),[byte](([int]$bytes.Length -shr 8) -band 0xFF),[byte]([int]$bytes.Length -band 0xFF))
$s.Write($hdr,0,4); $s.Write($bytes,0,$bytes.Length); $s.Flush()

$count = 0
while ($true) {
    $fr = Read-Frame $s
    $count++
    $frame = $fr.Text
    Write-Host ("[{0}] pre={1} len={2} head={3}" -f $count, $fr.Prefix, $fr.Len, $frame.Substring(0, [Math]::Min(60, $frame.Length)))
    try { $o = $frame | ConvertFrom-Json; Write-Host ("     type={0} textLen={1}" -f $o.type, $o.text.Length); if ($o.type -eq "ai_done") { break } }
    catch { Write-Host ("     PARSE ERR: {0}" -f $_.Exception.Message) }
}
Stop-Process -Id $server.Id -Force
