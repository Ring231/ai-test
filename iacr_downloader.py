#!/usr/bin/env python3
"""
IACR ePrint 论文自动下载工具
通过 RSS feed 检测新论文并下载 PDF，记录已下载列表避免重复。

用法:
    python iacr_downloader.py              # 下载所有新论文
    python iacr_downloader.py --list       # 仅列出新论文，不下载
    python iacr_downloader.py --reset      # 重置下载记录
"""

import os
import sys
import json
import time
import urllib.request
import urllib.error
import xml.etree.ElementTree as ET
from datetime import datetime
from pathlib import Path

# Windows 终端 UTF-8 支持
if sys.platform == 'win32':
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')

# 尝试导入 cloudscraper（用于绕过 Cloudflare 防护）
try:
    import cloudscraper
    _scraper = cloudscraper.create_scraper(
        browser={'browser': 'chrome', 'platform': 'windows', 'mobile': False}
    )
    HAS_CLOUDSCRAPER = True
except ImportError:
    _scraper = None
    HAS_CLOUDSCRAPER = False

# ============ 配置 ============
RSS_URL      = "https://eprint.iacr.org/rss/rss.xml"
DOWNLOAD_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "iacr_papers")
STATE_FILE   = os.path.join(os.path.dirname(os.path.abspath(__file__)), "iacr_state.json")
USER_AGENT   = ("Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
                 "AppleWebKit/537.36 (KHTML, like Gecko) "
                 "Chrome/131.0.0.0 Safari/537.36")
REQUEST_DELAY = 2  # 每次下载间暂停秒数（礼貌）
# ==============================


def load_state() -> dict:
    """加载已下载论文记录"""
    if os.path.exists(STATE_FILE):
        try:
            with open(STATE_FILE, 'r', encoding='utf-8') as f:
                return json.load(f)
        except (json.JSONDecodeError, IOError):
            pass
    return {"downloaded": [], "last_check": None}


def save_state(state: dict):
    """保存下载记录"""
    with open(STATE_FILE, 'w', encoding='utf-8') as f:
        json.dump(state, f, indent=2, ensure_ascii=False)


def fetch_rss() -> str:
    """获取 RSS feed 内容"""
    req = urllib.request.Request(RSS_URL, headers={
        "User-Agent": USER_AGENT,
        "Accept": "application/rss+xml, application/xml, text/xml, */*",
        "Accept-Language": "en-US,en;q=0.9",
        "Accept-Encoding": "gzip, deflate, br",
        "Referer": "https://eprint.iacr.org/",
        "Connection": "keep-alive",
    })
    with urllib.request.urlopen(req, timeout=30) as resp:
        data = resp.read()
        # 处理可能的 gzip 压缩
        encoding = resp.headers.get('Content-Encoding', '')
        if encoding == 'gzip':
            import gzip
            data = gzip.decompress(data)
        elif encoding == 'br':
            # brotli — python 3.x 的 urllib 通常已处理，这里兜底
            pass
        return data.decode('utf-8')


def parse_rss(xml_content: str) -> list[dict]:
    """解析 RSS XML，提取论文元数据"""
    root = ET.fromstring(xml_content)
    papers = []

    # RSS 2.0: <channel> → <item>
    for item in root.iter('item'):
        title       = item.find('title')
        link        = item.find('link')
        description = item.find('description')
        creator     = item.find('{http://purl.org/dc/elements/1.1/}creator')
        pub_date    = item.find('pubDate')
        enclosure   = item.find('enclosure')       # RSS 2.0 标准: 附件（PDF 直链）

        paper = {
            'title':       title.text.strip()       if title is not None and title.text       else 'Unknown',
            'link':        link.text.strip()        if link  is not None and link.text        else '',
            'description': description.text.strip() if description is not None and description.text else '',
            'authors':     creator.text.strip()     if creator is not None and creator.text   else '',
            'pub_date':    pub_date.text.strip()    if pub_date is not None and pub_date.text else '',
        }

        # 从 RSS enclosure 或 link 推导 PDF URL
        if enclosure is not None:
            paper['pdf_url'] = enclosure.get('url', '')
        elif paper['link']:
            paper['pdf_url'] = f"{paper['link']}.pdf"
        else:
            paper['pdf_url'] = ''

        # 从 link 提取论文 ID: https://eprint.iacr.org/YYYY/NNN
        if paper['link']:
            parts = paper['link'].rstrip('/').split('/')
            if len(parts) >= 2 and parts[-1].isdigit():
                paper['id'] = f"{parts[-2]}/{parts[-1]}"
            else:
                paper['id'] = paper['link'].rstrip('/').rsplit('/', 1)[-1]
        else:
            paper['id'] = ''

        papers.append(paper)

    return papers


def make_filename(paper: dict) -> str:
    """生成合法的 PDF 文件名: {年份}_{ID}_{标题}.pdf"""
    paper_id    = paper.get('id', 'unknown').replace('/', '_')
    safe_title  = paper['title'][:70].replace('/', '_').replace('\\', '_').replace(':', ' -')
    safe_title  = "".join(c for c in safe_title if c.isalnum() or c in (' ', '-', '_', '(', ')', '.', ','))

    filename = f"{paper_id}_{safe_title}.pdf"
    # Windows 路径长度限制
    if len(filename) > 200:
        filename = f"{paper_id}.pdf"
    return filename


def download_pdf(paper: dict, download_dir: str, dry_run: bool = False) -> bool:
    """下载单篇论文 PDF，使用 cloudscraper 绕过 Cloudflare 防护"""
    pdf_url = paper.get('pdf_url', '')
    if not pdf_url:
        print(f"    [跳过] 无 PDF 链接")
        return False

    filename = make_filename(paper)
    filepath = os.path.join(download_dir, filename)

    # 已存在则跳过
    if os.path.exists(filepath):
        print(f"    [已存在] {filename[:60]}")
        return True

    if dry_run:
        return True

    # 构建请求头（模拟真实浏览器）
    headers = {
        "User-Agent": USER_AGENT,
        "Accept": "application/pdf,*/*",
        "Accept-Language": "en-US,en;q=0.9",
        "Referer": paper.get('link', 'https://eprint.iacr.org/'),
        "Connection": "keep-alive",
    }

    data = None
    error_detail = ""

    # 策略1: 优先用 cloudscraper 绕过 Cloudflare
    if HAS_CLOUDSCRAPER:
        try:
            resp = _scraper.get(pdf_url, headers=headers, timeout=120)
            if resp.status_code == 200:
                data = resp.content
            else:
                error_detail = f"cloudscraper HTTP {resp.status_code}"
        except Exception as e:
            error_detail = f"cloudscraper Error: {e}"

    # 策略2: 回退到 urllib（适用于 cloudscraper 未安装或失败）
    if data is None:
        try:
            req = urllib.request.Request(pdf_url, headers=headers)
            with urllib.request.urlopen(req, timeout=120) as resp:
                data = resp.read()
        except urllib.error.HTTPError as e:
            print(f"    [HTTP {e.code}] 下载失败")
            return False
        except urllib.error.URLError as e:
            print(f"    [网络错误] {e.reason}")
            return False
        except Exception as e:
            print(f"    [错误] {e}")
            return False

    if data is None:
        print(f"    [失败] {error_detail}")
        return False

    # 验证是否为有效 PDF（而非 Cloudflare HTML 拦截页）
    if not data.startswith(b'%PDF'):
        # 打印返回内容的前100字符帮助诊断
        preview = data[:150].decode('utf-8', errors='replace').replace('\n', ' ')[:100]
        print(f"    [被拦截] 服务器返回了 HTML，非 PDF 文件")
        print(f"             内容预览: \"{preview}...\"")
        return False

    with open(filepath, 'wb') as f:
        f.write(data)

    size_kb = len(data) / 1024
    print(f"    [完成] {filename[:55]}  ({size_kb:.0f} KB)")
    return True


def main():
    print("=" * 62)
    print("  IACR ePrint 论文自动下载器")
    print(f"  运行时间: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}")
    print(f"  保存目录: {DOWNLOAD_DIR}")
    print("=" * 62)

    # 解析命令行参数
    list_only = '--list' in sys.argv
    reset     = '--reset' in sys.argv
    limit     = None
    for i, arg in enumerate(sys.argv):
        if arg == '--limit' and i + 1 < len(sys.argv):
            try:
                limit = int(sys.argv[i + 1])
            except ValueError:
                pass

    if reset:
        if os.path.exists(STATE_FILE):
            os.remove(STATE_FILE)
            print("\n  已重置下载记录。")

    # 确保下载目录存在
    os.makedirs(DOWNLOAD_DIR, exist_ok=True)

    # 加载已下载记录
    state      = load_state()
    downloaded = set(state.get("downloaded", []))
    print(f"\n  已记录 {len(downloaded)} 篇已下载论文")

    # 获取 RSS
    print(f"\n[1/3] 获取 RSS feed: {RSS_URL}")
    try:
        xml_content = fetch_rss()
    except urllib.error.HTTPError as e:
        print(f"  ✗ HTTP {e.code}: 无法访问 RSS feed，IACR 服务器可能暂时不可用。")
        sys.exit(1)
    except urllib.error.URLError as e:
        print(f"  ✗ 网络错误: {e.reason}")
        sys.exit(1)
    except Exception as e:
        print(f"  ✗ 未知错误: {e}")
        sys.exit(1)

    # 解析论文
    print(f"[2/3] 解析论文列表...")
    papers = parse_rss(xml_content)
    print(f"  共 {len(papers)} 篇论文")

    # 筛选新论文
    new_papers = []
    for p in papers:
        pid = p.get('id', '')
        if pid and pid not in downloaded:
            new_papers.append(p)

    if not new_papers:
        print(f"\n[3/3] 无新论文 ✓")
        state["last_check"] = datetime.now().isoformat()
        save_state(state)
        return

    # 限制下载数量
    if limit and limit < len(new_papers):
        new_papers = new_papers[:limit]
        print(f"[3/3] 共 {len(new_papers)} 篇新论文（已限 {limit} 篇）.\n")
    else:
        print(f"[3/3] 发现 {len(new_papers)} 篇新论文.\n")

    # 逐一下载
    success = 0
    for i, paper in enumerate(new_papers, 1):
        print(f"  [{i:>3}/{len(new_papers)}] {paper['title'][:75]}")
        print(f"         {paper.get('pub_date', '')[:25]}  |  {paper.get('authors', '')[:40]}")

        pid = paper.get('id', '')
        if download_pdf(paper, DOWNLOAD_DIR, dry_run=list_only):
            success += 1
            if pid:
                downloaded.add(pid)

        if not list_only and i < len(new_papers):
            time.sleep(REQUEST_DELAY)

    # 保存状态
    state["downloaded"] = list(downloaded)
    state["last_check"] = datetime.now().isoformat()
    state["last_count"] = len(downloaded)
    save_state(state)

    # 汇总
    print("\n" + "=" * 62)
    if list_only:
        print(f"  [预览模式] 共 {len(new_papers)} 篇待下载")
    else:
        print(f"  下载完成: {success}/{len(new_papers)} 篇")
    print(f"  累计论文: {len(downloaded)} 篇")
    print("=" * 62)


if __name__ == "__main__":
    main()
