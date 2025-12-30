import time
import xml.etree.ElementTree as ET

from parsingUtils import *
from mongoUtils import *

def process_pmc_articles(max_sitemap_pages=None, max_articles=None, delay=1.0):
    sitemap_pages = get_sitemap_pages()
    if max_sitemap_pages:
        sitemap_pages = sitemap_pages[:max_sitemap_pages]
    for sitemap_url in sitemap_pages:
        links = get_article_links(sitemap_url)
        if max_articles:
            links = links[:max_articles]
        for link in links:
            print(f"PMC Статья: {link}")
            try:
                article = parse_pmc_article(link)
                save_article_mongo(article)
                time.sleep(delay)
            except Exception as e:
                print(f"Ошибка при парсинге PMC {link}: {e}")
                time.sleep(delay)

def process_oae_articles(max_sitemap_pages=None, max_articles=None, delay=1.0):
    for page in range(1, max_sitemap_pages + 1):
        links = get_oae_article_list(page)
        if max_articles:
            links = links[:max_articles]
        for link in links:
            print(f"OAE статья: {link['url']}")
            try:
                article = parse_oae_article(link["url"])
                save_article_mongo(article)
                time.sleep(delay)
            except Exception as e:
                print(f"Ошибка при парсинге OAE {link}: {e}")
                time.sleep(delay)


if __name__ == "__main__":
    create_index()
    process_pmc_articles(max_sitemap_pages=1, delay=1.5)
    process_oae_articles(max_sitemap_pages=1, delay=1.5)