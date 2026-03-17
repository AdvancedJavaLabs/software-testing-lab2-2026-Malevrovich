import pytest
from datetime import datetime, timedelta


async def test_user_registration(service_client):
    """Тест регистрации пользователя"""
    response = await service_client.post(
        "/register",
        params={"userId": "user1", "userName": "Alice"},
    )
    assert response.status == 200
    assert response.text == "User registered: true"


async def test_record_session(service_client):
    """Тест записи сессии"""
    now = datetime.now()
    login_time = (now - timedelta(hours=1)).isoformat()
    logout_time = now.isoformat()

    response = await service_client.post(
        "/recordSession",
        params={
            "userId": "user1",
            "loginTime": login_time,
            "logoutTime": logout_time,
        },
    )
    assert response.status == 200
    assert response.text == "Session recorded"


async def test_get_total_activity(service_client):
    """Тест получения общего времени активности"""
    response = await service_client.get(
        "/totalActivity",
        params={"userId": "user1"},
    )
    assert response.status == 200
    assert "Total activity:" in response.text
    assert "minutes" in response.text