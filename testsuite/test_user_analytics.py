import pytest
from datetime import datetime, timedelta
import uuid
import json


# ----------------------------------------------------------------------
# Вспомогательные функции
# ----------------------------------------------------------------------
async def register_user(service_client, user_id: str, user_name: str = "Test User"):
    """Регистрирует пользователя и проверяет успешность."""
    response = await service_client.post("/register", params={"userId": user_id, "userName": user_name})
    assert response.status == 200
    assert response.text == "User registered: true"
    return response


async def record_session(service_client, user_id: str, login_time: str, logout_time: str):
    """Записывает сессию и возвращает ответ."""
    response = await service_client.post(
        "/recordSession",
        params={"userId": user_id, "loginTime": login_time, "logoutTime": logout_time},
    )
    return response


# ----------------------------------------------------------------------
# Фикстуры
# ----------------------------------------------------------------------
@pytest.fixture()
async def registered_user(service_client):
    """Создаёт и возвращает ID зарегистрированного пользователя."""
    user_id = str(uuid.uuid4())
    await register_user(service_client, user_id, "Test User")
    return user_id


@pytest.fixture(scope='session')
def fixed_datetime():
    """Возвращает фиксированную дату и время для предсказуемых тестов."""
    return datetime(2025, 1, 15, 12, 0, 0)


# ----------------------------------------------------------------------
# Тесты для POST /register (изолированы по user_id)
# ----------------------------------------------------------------------
@pytest.mark.parametrize("user_id,user_name,expected_status,expected_text", [
    ("", "Alice", 400, "Missing parameters"),
    ("user1", "", 400, "Missing parameters"),
    ("   ", "Alice", 400, "Missing parameters"),
    ("user1", "   ", 400, "Missing parameters"),
])
async def test_register_bad_params(service_client, user_id, user_name, expected_status, expected_text):
    """Проверка регистрации пользователя с невалидными параметрами."""
    response = await service_client.post("/register", params={"userId": user_id, "userName": user_name})
    assert response.status == expected_status
    assert response.text == expected_text


async def test_register_ok(service_client):
    """Успешная регистрация пользователя."""
    user_id = str(uuid.uuid4())
    response = await service_client.post("/register", params={"userId": user_id, "userName": 'Bob'})
    assert response.status == 200
    assert response.text == 'User registered: true'


async def test_register_duplicate(service_client, registered_user):
    """Повторная регистрация того же пользователя должна вернуть false."""
    response = await service_client.post("/register", params={"userId": registered_user, "userName": "Alice"})
    assert response.status == 200
    assert response.text == "User registered: false"


# ----------------------------------------------------------------------
# Тесты для POST /recordSession
# ----------------------------------------------------------------------
async def test_record_session_success(service_client, registered_user):
    """Позитивный тест записи сессии."""
    now = datetime.now()
    login = (now - timedelta(hours=1)).isoformat()
    logout = now.isoformat()

    response = await record_session(service_client, registered_user, login, logout)
    assert response.status == 200
    assert response.text == "Session recorded"


async def test_record_session_missing_params(service_client):
    """Отсутствие обязательных параметров."""
    user_id = str(uuid.uuid4())

    # Нет userId
    response = await service_client.post("/recordSession", params={"loginTime": "2025-01-01T00:00:00", "logoutTime": "2025-01-01T01:00:00"})
    assert response.status == 400
    assert "Missing parameters" in response.text

    # Нет loginTime
    response = await service_client.post("/recordSession", params={"userId": user_id, "logoutTime": "2025-01-01T01:00:00"})
    assert response.status == 400
    assert "Missing parameters" in response.text

    # Нет logoutTime
    response = await service_client.post("/recordSession", params={"userId": user_id, "loginTime": "2025-01-01T00:00:00"})
    assert response.status == 400
    assert "Missing parameters" in response.text


@pytest.mark.parametrize(
    "login_time, logout_time, expected_status, expected_substrings",
    [
        ("2025-01-01", "2025-01-01T01:00:00", 400, ["Invalid datetime format"]),
        ("2025/01/01T00:00:00", "2025-01-01T01:00:00", 400, ["Invalid datetime format"]),
        ("2025-01-01T25:00:00", "2025-01-01T01:00:00", 400, ["Invalid datetime format", "Invalid data"]),
    ]
)
async def test_record_session_invalid_date_format(service_client, registered_user, login_time, logout_time, expected_status, expected_substrings):
    """Параметризованная проверка неверных форматов даты."""
    response = await service_client.post(
        "/recordSession",
        params={"userId": registered_user, "loginTime": login_time, "logoutTime": logout_time}
    )
    assert response.status == expected_status
    assert any(sub in response.text for sub in expected_substrings), \
        f"Response text '{response.text}' does not contain any of {expected_substrings}"


async def test_record_session_user_not_found(service_client):
    """Попытка записать сессию для несуществующего пользователя."""
    user_id = "nonexistent-" + str(uuid.uuid4())
    now = datetime.now()
    login = (now - timedelta(hours=1)).isoformat()
    logout = now.isoformat()

    response = await record_session(service_client, user_id, login, logout)
    assert response.status == 404
    assert response.text == "User not found"


@pytest.mark.parametrize("login_offset,logout_offset,expected_status,expected_text", [
    (1, 0, 400, "Invalid data"),    # logout раньше login
    (1, 1, 200, "Session recorded"), # нулевая длительность
    (2, 1, 200, "Session recorded"), # положительная 1 час
    (1, 1.5, 200, "Session recorded"), # дробная 0.5 часа
])
async def test_record_session_boundary_durations(service_client, registered_user, login_offset, logout_offset, expected_status, expected_text):
    """Проверка граничных длительностей сессий (в часах)."""
    base = datetime.now()
    login = (base - timedelta(hours=login_offset)).isoformat()
    logout = (base - timedelta(hours=logout_offset)).isoformat()

    response = await record_session(service_client, registered_user, login, logout)
    assert response.status == expected_status
    if expected_status == 200:
        assert response.text == expected_text
    else:
        assert "Invalid data" in response.text or "logout before login" in response.text


# ----------------------------------------------------------------------
# Тесты для GET /totalActivity
# ----------------------------------------------------------------------
async def test_total_activity_single_session(service_client, registered_user):
    """Активность после одной сессии 60 минут."""
    now = datetime.now()
    login = (now - timedelta(minutes=60)).isoformat()
    logout = now.isoformat()
    await record_session(service_client, registered_user, login, logout)

    response = await service_client.get("/totalActivity", params={"userId": registered_user})
    assert response.status == 200
    assert response.text == "Total activity: 60 minutes"


async def test_total_activity_multiple_sessions(service_client, registered_user):
    """Суммирование нескольких сессий (30 + 45 = 75 минут)."""
    now = datetime.now()
    login1 = (now - timedelta(minutes=30)).isoformat()
    logout1 = now.isoformat()
    await record_session(service_client, registered_user, login1, logout1)

    later = now + timedelta(hours=1)
    login2 = (later - timedelta(minutes=45)).isoformat()
    logout2 = later.isoformat()
    await record_session(service_client, registered_user, login2, logout2)

    response = await service_client.get("/totalActivity", params={"userId": registered_user})
    assert response.status == 200
    assert response.text == "Total activity: 75 minutes"


async def test_total_activity_zero_sessions(service_client, registered_user):
    """Пользователь без сессий."""
    response = await service_client.get("/totalActivity", params={"userId": registered_user})
    assert response.status == 200
    assert response.text == "Total activity: 0 minutes"


async def test_total_activity_user_not_found(service_client):
    """Несуществующий пользователь."""
    response = await service_client.get("/totalActivity", params={"userId": "unknown-" + str(uuid.uuid4())})
    assert response.status == 200
    assert response.text == "Total activity: 0 minutes"


async def test_total_activity_missing_user_id(service_client):
    """Отсутствует userId."""
    response = await service_client.get("/totalActivity", params={})
    assert response.status == 400
    assert "Missing userId" in response.text


# ----------------------------------------------------------------------
# Тесты для GET /inactiveUsers
# ----------------------------------------------------------------------
async def test_inactive_users_basic(service_client):
    """Поиск неактивных пользователей (должен вернуть только неактивного)."""
    user_active = str(uuid.uuid4())
    user_inactive = str(uuid.uuid4())

    await register_user(service_client, user_active, "Active")
    await register_user(service_client, user_inactive, "Inactive")

    now = datetime.now()
    # Активный сегодня
    login_active = (now - timedelta(hours=1)).isoformat()
    logout_active = now.isoformat()
    await record_session(service_client, user_active, login_active, logout_active)

    # Неактивный 10 дней назад
    old = now - timedelta(days=10)
    login_old = (old - timedelta(hours=1)).isoformat()
    logout_old = old.isoformat()
    await record_session(service_client, user_inactive, login_old, logout_old)

    response = await service_client.get("/inactiveUsers", params={"days": "5"})
    assert response.status == 200
    assert "application/json" in response.headers["Content-Type"] 
    data = json.loads(response.text)
    assert user_inactive in data
    assert user_active not in data


async def test_inactive_users_zero_days(service_client):
    """days = 0: пользователи без активности сегодня."""
    user_active = str(uuid.uuid4())
    user_inactive = str(uuid.uuid4())

    await register_user(service_client, user_active)
    await register_user(service_client, user_inactive)

    now = datetime.now()
    login_active = (now - timedelta(hours=1)).isoformat()
    logout_active = now.isoformat()
    await record_session(service_client, user_active, login_active, logout_active)

    yesterday = now - timedelta(days=1)
    login_y = (yesterday - timedelta(hours=1)).isoformat()
    logout_y = yesterday.isoformat()
    await record_session(service_client, user_inactive, login_y, logout_y)

    response = await service_client.get("/inactiveUsers", params={"days": "0"})
    assert response.status == 200
    data = json.loads(response.text)
    assert user_inactive in data
    assert user_active not in data


async def test_inactive_users_negative_days(service_client):
    """Отрицательное значение days (ожидается 400)."""
    response = await service_client.get("/inactiveUsers", params={"days": "-5"})
    assert response.status == 400
    assert "Invalid number format" in response.text


async def test_inactive_users_missing_days(service_client):
    """Отсутствует параметр days."""
    response = await service_client.get("/inactiveUsers", params={})
    assert response.status == 400
    assert "Missing days parameter" in response.text


async def test_inactive_users_invalid_days_format(service_client):
    """days не является числом."""
    response = await service_client.get("/inactiveUsers", params={"days": "abc"})
    assert response.status == 400
    assert "Invalid number format for days" in response.text


# ----------------------------------------------------------------------
# Тесты для GET /monthlyActivity
# ----------------------------------------------------------------------
async def test_monthly_activity_basic(service_client, registered_user, fixed_datetime):
    """Получение активности за январь 2025."""
    base = fixed_datetime

    # Сессия 10 января 60 минут
    jan10 = base.replace(day=10)
    login = (jan10 - timedelta(minutes=60)).isoformat()
    logout = jan10.isoformat()
    await record_session(service_client, registered_user, login, logout)

    # Сессия 15 января 30 минут
    jan15 = base.replace(day=15)
    login2 = (jan15 - timedelta(minutes=30)).isoformat()
    logout2 = jan15.isoformat()
    await record_session(service_client, registered_user, login2, logout2)

    response = await service_client.get("/monthlyActivity", params={"userId": registered_user, "month": "2025-01"})
    assert response.status == 200
    assert "application/json" in response.headers["Content-Type"] 
    data = json.loads(response.text)

    # Проверяем, что есть ключи, соответствующие 10 и 15 числам
    assert "10" in data or "2025-01-10" in data
    assert "15" in data or "2025-01-15" in data

    day10_key = next(k for k in data if k.endswith("10") or k == "10")
    day15_key = next(k for k in data if k.endswith("15") or k == "15")
    assert data[day10_key] == 60
    assert data[day15_key] == 30


async def test_monthly_activity_empty(service_client, registered_user, fixed_datetime):
    """Пользователь без активности в указанном месяце."""
    # Сессия в феврале
    base = fixed_datetime.replace(month=2)
    login = (base - timedelta(hours=1)).isoformat()
    logout = base.isoformat()
    await record_session(service_client, registered_user, login, logout)

    response = await service_client.get("/monthlyActivity", params={"userId": registered_user, "month": "2025-01"})
    assert response.status == 200
    data = json.loads(response.text)
    assert data == {}


async def test_monthly_activity_user_not_found(service_client):
    """Несуществующий пользователь."""
    user_id = "unknown-" + str(uuid.uuid4())
    response = await service_client.get("/monthlyActivity", params={"userId": user_id, "month": "2025-01"})
    assert response.status == 404


async def test_monthly_activity_missing_params(service_client, registered_user):
    """Отсутствие параметров."""
    # Нет userId
    response = await service_client.get("/monthlyActivity", params={"month": "2025-01"})
    assert response.status == 400
    assert "Missing parameters" in response.text

    # Нет month
    response = await service_client.get("/monthlyActivity", params={"userId": registered_user})
    assert response.status == 400
    assert "Missing parameters" in response.text


async def test_monthly_activity_invalid_month_format(service_client, registered_user):
    """Неверный формат month."""
    # Неправильный разделитель
    response = await service_client.get("/monthlyActivity", params={"userId": registered_user, "month": "2025/01"})
    assert response.status == 400
    assert "Invalid year-month format" in response.text

    # Неверный месяц
    response = await service_client.get("/monthlyActivity", params={"userId": registered_user, "month": "2025-13"})
    assert response.status == 400
    assert "Invalid year-month format" in response.text

