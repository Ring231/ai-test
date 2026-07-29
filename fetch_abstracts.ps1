$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$headers = @{
    'User-Agent' = 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36'
    'Accept' = 'text/html,application/xhtml+xml'
}

$links = @(
    'https://eprint.iacr.org/2026/1471',
    'https://eprint.iacr.org/2026/957',
    'https://eprint.iacr.org/2026/322',
    'https://eprint.iacr.org/2026/198',
    'https://eprint.iacr.org/2025/445'
)

$results = @()

foreach ($url in $links) {
    $html = (Invoke-WebRequest -Uri $url -Headers $headers -UseBasicParsing -TimeoutSec 30).Content

    # Title
    $title = ''
    if ($html -match '<title>(.*?)</title>') { 
        $title = [System.Net.WebUtility]::HtmlDecode($Matches[1].Trim())
    }

    # Authors
    $authors_matches = [regex]::Matches($html, '<meta\s+name="citation_author"\s+content="([^"]*)"')
    $authors = ($authors_matches | ForEach-Object { $_.Groups[1].Value }) -join ', '

    # Abstract - first try og:description (has full abstract)
    $abstract = ''
    if ($html -match '<meta\s+property="og:description"\s+content="([^"]*)"') {
        $abstract = [System.Net.WebUtility]::HtmlDecode($Matches[1])
    }
    # Fallback: body <p> after <h5>Abstract</h5>
    if (-not $abstract -and $html -match '<h5[^>]*>\s*Abstract\s*</h5>\s*<p[^>]*>(.*?)</p>') {
        $raw = $Matches[1] -replace '<[^>]+>', '' -replace '\s+', ' '
        $abstract = [System.Net.WebUtility]::HtmlDecode($raw.Trim())
    }

    $short_id = $url -replace 'https://eprint.iacr.org/', ''
    $results += [PSCustomObject]@{ID=$short_id; Title=$title; Authors=$authors; Abstract=$abstract}

    Start-Sleep -Milliseconds 800
}

# Output nicely formatted
$output = "PAPER ABSTRACTS - IACR ePrint Latest Papers`r`n`r`n"
foreach ($r in $results) {
    $output += "=" * 72 + "`r`n"
    $output += "TITLE:   $($r.Title)`r`n"
    $output += "ID:      $($r.ID)`r`n"
    $output += "AUTHORS: $($r.Authors)`r`n"
    $output += "`r`nABSTRACT:`r`n"
    # Word wrap
    $words = $r.Abstract -split ' '
    $line = ''
    foreach ($w in $words) {
        if (($line + $w).Length -gt 85) {
            $output += "  $line`r`n"
            $line = $w
        } else {
            if ($line) { $line += " $w" } else { $line = $w }
        }
    }
    if ($line) { $output += "  $line`r`n" }
    $output += "`r`n"
}

$output | Set-Content -Encoding utf8 'paper_summaries.txt'

# Also save JSON
$results | ConvertTo-Json -Depth 2 | Set-Content -Encoding utf8 'papers_abstracts.json'

Write-Host $output
