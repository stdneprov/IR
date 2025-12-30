import requests
from bs4 import BeautifulSoup
import xml.etree.ElementTree as ET

PMC_BASE_URL = "https://pmc.ncbi.nlm.nih.gov"
PMC_SITEMAP_INDEX = PMC_BASE_URL + "/sitemap/"
HEADERS = {"User-Agent": "lab-crawler/1.0 (mailto:example@example.com)"} 

AJTMH_BASE_URL = "https://www.ajtmh.org"
AJTMH_LIST_URL = AJTMH_BASE_URL + "/par/articles"

def parse_pmc_article(url):
    response = requests.get(url, headers=HEADERS)
    response.raise_for_status()
    soup = BeautifulSoup(response.text, "html.parser")

    title_tag = soup.find("h1")
    title = title_tag.get_text(strip=True) if title_tag else "Без названия"

    article_content_tag = soup.find("section", attrs={"aria-label": "Article content"})
    content = extract_full_text(article_content_tag) if article_content_tag else ""

    return {
        "url": url,
        "title": title,
        "raw_html": content,
    }

def parse_AJTMH_article(url):
    response = requests.get(url, headers=HEADERS)
    response.raise_for_status()
    soup = BeautifulSoup(response.text, "html.parser")

    title_tag = soup.find("h1")
    if not title_tag:
        title_tag = soup.select_one(".cite_article_tit span")
    title = title_tag.get_text(strip=True) if title_tag else "Без названия"

    text_blocks = []

    for block in soup.select(".article_cont p, .article-section p, .article-detail-content p"):
        txt = block.get_text(" ", strip=True)
        if txt:
            text_blocks.append(txt)

    content = "\n".join(text_blocks)

    return {
        "url": url,
        "title": title,
        "content": content
    }

def extract_full_text(section):
    content = []
    for level in ["h2", "h3", "h4"]:
        header_tag = section.find(level)
        if header_tag:
            content.append(f"\n=== {header_tag.get_text(strip=True)} ===\n")

    for p in section.find_all("p", recursive=False):
        text = p.get_text(strip=True)
        if text:
            content.append(text)

    for sub in section.find_all("section", recursive=False):
        content.append(extract_full_text(sub))

    return "\n".join(content)


def get_sitemap_pages():
    response = requests.get(PMC_SITEMAP_INDEX, headers=HEADERS)
    response.raise_for_status()
    soup = BeautifulSoup(response.content, "xml")
    return [loc.get_text() for loc in soup.find_all("loc")]

def get_article_links(sitemap_url):
    response = requests.get(sitemap_url, headers=HEADERS)
    response.raise_for_status()
    soup = BeautifulSoup(response.content, "xml")
    return [url.get_text() for url in soup.find_all("loc")]

def get_AJTMH_article_list(page=1, page_size=18, years="2014,2025"):
    params = {
        "page": page,
        "page_size": page_size,
        "year": years
    }
    url = AJTMH_LIST_URL

    response = requests.get(url, params=params, headers=HEADERS)
    response.raise_for_status()

    soup = BeautifulSoup(response.text, "html.parser")

    articles = []

    for item in soup.select(".article_item"):
        link_tag = item.select_one(".article-abs a")
        if not link_tag:
            continue

        rel_url = link_tag["href"]
        full_url = AJTMH_BASE_URL + rel_url

        articles.append({
            "url": full_url
        })

    return articles