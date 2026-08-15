# 端到端集成测试：启动 ChatServer，用两个 TCP 客户端模拟登录/聊天/AI 流式对话
# 用法：tools\integration_test.ps1

$ErrorActionPreference = "Stop"
$server = $null
$results = @()

function Write-Check([bool]$ok, [string]$name) {
    $script:results += [pscustomobject]@{ Name = $name; Ok = $ok }
    Write-Host ("{0} {1}" -f ($(if ($ok) { "[PASS]" } else { "[FAIL]" })), $name)
}

function Read-Exact($stream, [int]$count) {
    $buf = New-Object byte[] $count
    $read = 0
    while ($read -lt $count) {
        $n = $stream.Read($buf, $read, $count - $read)
        if ($n -le 0) { throw "connection closed" }
        $read += $n
    }
    return ,$buf
}

function Read-Frame($stream) {
    $h = Read-Exact $stream 4
    # 注意：PS 5.1 中 [byte] 参与 -shl 不会提升为 int，必须显式转换
    $len = ([int]$h[0] * 16777216) + ([int]$h[1] * 65536) +
           ([int]$h[2] * 256) + [int]$h[3]
    if ($len -gt 4MB) { throw "frame too large" }
    $data = Read-Exact $stream $len
    return [System.Text.Encoding]::UTF8.GetString($data)
}

function Send-Json($client, [string]$json) {
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($json)
    $header = [byte[]]@(
        [byte](([int]$bytes.Length -shr 24) -band 0xFF),
        [byte](([int]$bytes.Length -shr 16) -band 0xFF),
        [byte](([int]$bytes.Length -shr 8) -band 0xFF),
        [byte]([int]$bytes.Length -band 0xFF)
    )
    $client.GetStream().Write($header, 0, 4)
    $client.GetStream().Write($bytes, 0, $bytes.Length)
    $client.GetStream().Flush()
}

function Wait-Frames($stream, [int]$count, [int]$timeoutMs = 8000) {
    $stream.ReadTimeout = $timeoutMs
    $frames = @()
    while ($frames.Count -lt $count) {
        $frames += Read-Frame $stream
    }
    return ,$frames
}

function Wait-Type($stream, [string]$type, [int]$timeoutMs = 8000) {
    $stream.ReadTimeout = $timeoutMs
    while ($true) {
        $frame = Read-Frame $stream
        $msg = $frame | ConvertFrom-Json
        if ($msg.type -eq $type) { return $msg }
    }
}

try {
    # 1. 启动服务器
    $serverPath = Join-Path $PSScriptRoot "..\build\ChatServer.exe"
    $server = Start-Process -FilePath $serverPath -WorkingDirectory (Join-Path $PSScriptRoot "..") `
        -WindowStyle Hidden -PassThru
    $ready = $false
    for ($i = 0; $i -lt 20; $i++) {
        Start-Sleep -Milliseconds 300
        try {
            $probe = [System.Net.Sockets.TcpClient]::new()
            $probe.Connect("127.0.0.1", 8899)
            $probe.Close()
            $ready = $true
            break
        } catch { }
    }
    Write-Check $ready "server listening on 8899"
    if (-not $ready) { throw "server not ready" }

    # 2. 客户端 A 登录
    $a = [System.Net.Sockets.TcpClient]::new()
    $a.Connect("127.0.0.1", 8899)
    Send-Json $a '{"type":"login","from":"张三","msgId":"a1"}'
    $loginA = Wait-Type $a.GetStream() "login_ok"
    Write-Check ($loginA.payload.users -contains "张三") "user A login ok"

    # 3. 客户端 B 登录
    $b = [System.Net.Sockets.TcpClient]::new()
    $b.Connect("127.0.0.1", 8899)
    Send-Json $b '{"type":"login","from":"李四","msgId":"b1"}'
    $loginB = Wait-Type $b.GetStream() "login_ok"
    $usersB = @($loginB.payload.users)
    Write-Check (($usersB -contains "张三") -and ($usersB -contains "李四")) `
        "user list contains both"

    # 4. A 发消息给 B
    Send-Json $a '{"type":"chat","from":"张三","to":"李四","msgId":"m1","text":"你好李四"}'
    $chatAtB = Wait-Type $b.GetStream() "chat"
    Write-Check (($chatAtB.from -eq "张三") -and ($chatAtB.text -eq "你好李四")) `
        "A -> B text message routed"

    # 5. B 请求 AI 多轮对话（demo 模式流式）
    Send-Json $b '{"type":"ai_chat","from":"李四","msgId":"ai1","payload":{"messages":[{"role":"user","content":"你好"}]}}'
    $deltas = ""
    $full = ""
    $streamB = $b.GetStream()
    $streamB.ReadTimeout = 10000
    while ($true) {
        $frame = Read-Frame $streamB
        $o = $frame | ConvertFrom-Json
        if ($o.type -eq "ai_chunk" -and $o.msgId -eq "ai1") { $deltas += $o.text; continue }
        if ($o.type -eq "ai_done") { $full = $o.text; break }
    }
    Write-Check ($full.Contains("演示模式") -and $deltas -eq $full) `
        "AI streaming (deltas == full text)"

    # 6. B 请求情感分析
    Send-Json $b '{"type":"ai_analyze_req","from":"李四","msgId":"m1","text":"今天天气真好"}'
    $analyze = Wait-Type $b.GetStream() "ai_analyze"
    Write-Check ($analyze.msgId -eq "m1" -and $analyze.payload.sentiment -ne "") `
        "sentiment analysis returned"

    # 7. 重复昵称被拒绝
    $c = [System.Net.Sockets.TcpClient]::new()
    $c.Connect("127.0.0.1", 8899)
    Send-Json $c '{"type":"login","from":"张三","msgId":"c1"}'
    $dupErr = Wait-Type $c.GetStream() "error"
    Write-Check $dupErr.text.Contains("占用") "duplicate nick rejected"

    $a.Close(); $b.Close(); $c.Close()
}
catch {
    Write-Host ("EXCEPTION: {0}" -f $_.Exception.Message)
    Write-Check $false "test finished without exception"
}
finally {
    if ($server -and -not $server.HasExited) {
        Stop-Process -Id $server.Id -Force
    }
}

$failed = @($results | Where-Object { -not $_.Ok }).Count
Write-Host ("RESULT: {0} passed, {1} failed" -f ($results.Count - $failed), $failed)
exit $(if ($failed -eq 0) { 0 } else { 1 })
