[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$headers = @{
    'User-Agent' = 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36'
    'Accept' = 'text/html,application/xhtml+xml'
}

# 1. 获取 RSS，筛选当天论文
$rssHeaders = @{
    'User-Agent' = 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36'
    'Accept' = 'application/rss+xml, application/xml, text/xml'
}
$rssResp = Invoke-WebRequest -Uri 'https://eprint.iacr.org/rss/rss.xml' -Headers $rssHeaders -UseBasicParsing
[xml]$rss = $rssResp.Content

$today = Get-Date
$papers = @()
foreach ($item in $rss.rss.channel.item) {
    $pubDate = $item.pubDate
    if (-not $pubDate) { continue }
    try {
        $dt = [DateTime]::ParseExact($pubDate, 'ddd, dd MMM yyyy HH:mm:ss zzz', [Globalization.CultureInfo]::InvariantCulture)
        if ($dt.Date -eq $today.Date) {
            $papers += [PSCustomObject]@{
                Title   = $item.title
                Link    = $item.link
                Creator = $item.creator -replace '#text', ''
            }
        }
    } catch { }
}

# 2. 如果当天没新论文，回退取最近5篇
if ($papers.Count -eq 0) {
    $count = 0
    foreach ($item in $rss.rss.channel.item) {
        $papers += [PSCustomObject]@{
            Title   = $item.title
            Link    = $item.link
            Creator = $item.creator -replace '#text', ''
        }
        $count++
        if ($count -ge 5) { break }
    }
}

# 3. 抓取每篇论文的摘要
$results = @()
foreach ($paper in $papers) {
    try {
        $html = (Invoke-WebRequest -Uri $paper.Link -Headers $headers -UseBasicParsing -TimeoutSec 20).Content
        
        $title = ''
        if ($html -match '<title>(.*?)</title>') {
            $title = [Net.WebUtility]::HtmlDecode($Matches[1].Trim())
        }
        
        $authorsMatches = [regex]::Matches($html, '<meta\s+name="citation_author"\s+content="([^"]*)"')
        $authors = ($authorsMatches | % { $_.Groups[1].Value }) -join ', '
        
        $abstract = ''
        if ($html -match '<meta\s+property="og:description"\s+content="([^"]*)"') {
            $abstract = [Net.WebUtility]::HtmlDecode($Matches[1])
        }
        if (-not $abstract -and $html -match '<h5[^>]*>\s*Abstract\s*</h5>\s*<p[^>]*>(.*?)</p>') {
            $raw = $Matches[1] -replace '<[^>]+>', '' -replace '\s+', ' '
            $abstract = [Net.WebUtility]::HtmlDecode($raw.Trim())
        }
        
        $shortId = $paper.Link -replace 'https://eprint.iacr.org/', ''
        $results += [PSCustomObject]@{
            ID       = $shortId
            Title    = if ($title) { $title } else { $paper.Title }
            Authors  = $authors
            Abstract = $abstract
        }
    } catch {
        $shortId = $paper.Link -replace 'https://eprint.iacr.org/', ''
        $results += [PSCustomObject]@{
            ID       = $shortId
            Title    = $paper.Title
            Authors  = ''
            Abstract = "[ERROR: $($_.Exception.Message)]"
        }
    }
    Start-Sleep -Milliseconds 800
}

# 4. 保存 JSON 供 AI 后续处理生成中文简介
$results | ConvertTo-Json -Depth 2 | Set-Content -Encoding utf8 (Join-Path $PSScriptRoot 'papers_raw.json')
Write-Host "Saved $($results.Count) papers to papers_raw.json"
Write-Host (@('DATE:', (Get-Date -Format 'yyyy-MM-dd HH:mm:ss')) -join ' ')
Write-Host (@('TODAY_NEW:', ($papers.Count -eq $results.Count -and $dt.Date -eq $today.Date)) -join ' ')
