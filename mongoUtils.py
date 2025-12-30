from pymongo import MongoClient, errors

client = MongoClient("mongodb://admin:password@localhost:27017/robotdb?authSource=admin")
db = client["articles"]
collection = db["articles"]

def create_index():
    try:
        collection.create_index("url", unique=True)
    except errors.OperationFailure:
        print(f"Ошибка при создании индекса")

def save_article_mongo(article: dict):
    try:
        print(f"Статья {article['url']} пытаемся сохранить")
        collection.insert_one(article)
        print(f"Статья {article['url']} сохранена в MongoDB")
    except errors.DuplicateKeyError:
        print(f"Статья {article['url']} уже есть в базе")
    except Exception as e:
        print(f"Ошибка при сохранении статьи {article['url']}{e}")