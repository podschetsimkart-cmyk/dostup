// Интерфейс веб-просмотрщика «Доступ» — только русский язык, словарь встроен (без загрузки из сети).
export const SUPPORTED_LOCALES = ['ru'];

const BASE_DICT = {
  "stage.aria": "Удалённый рабочий стол",
  "hud.connecting": "Подключение…",
  "hud.waiting": "Ожидание…",
  "hud.loss": "потери {pct}%",
  "net.slowHint": "Медленное соединение",
  "net.slowHintCheckRelay": "Медленное соединение · проверьте ретранслятор в «Поток»",
  "net.switchedH264": "Переключено на H.264 для плавности.",
  "toast.dismiss": "Закрыть",
  "drop.downloads.title": "Загрузки",
  "drop.desktop.title": "Рабочий стол",
  "drop.clipboard.title": "Буфер обмена",
  "drop.default": "По умолчанию",
  "drop.copyToDesktop": "Копировать на рабочий стол",
  "drop.copyToFolder": "Копировать в {name}",
  "drop.copyToDownloads": "Копировать в «Загрузки»",
  "drop.pasteInto": "Отпустите, чтобы вставить в {name}",
  "mouse.controls": "Кнопки мыши",
  "mouse.left.aria": "Левый клик или удерживайте для перетаскивания",
  "mouse.mid.aria": "Средний клик или удерживайте для перетаскивания",
  "mouse.right.aria": "Правый клик или удерживайте для перетаскивания",
  "keys.special": "Спецклавиши",
  "keys.hide": "Скрыть клавиатуру",
  "conn.connecting": "Подключение к рабочему столу…",
  "conn.connectingTo": "Подключение к {name}…",
  "conn.authPrompt": "Введите код доступа для подключения",
  "conn.authPlaceholder": "Код доступа",
  "conn.connect": "Подключиться",
  "conn.badToken": "Неверный код доступа.",
  "conn.switchDirection": "Отключить и переключить",
  "conn.cancel": "Отмена",
  "conn.reconnect": "Переподключиться",
  "conn.failed": "Не удалось подключиться к удалённому рабочему столу.",
  "ai.copy": "Копировать для ИИ",
  "ai.copied": "Скопировано · вставьте в ИИ",
  "conn.enableDataSaver": "Включить экономию трафика",
  "conn.tryH264": "Переключить на H.264",
  "conn.diagIce": "Подключение к компьютеру…",
  "conn.diagNoVideo": "Подключено · ожидание видео…",
  "conn.diagDecode": "Подключено · запуск видео…",
  "conn.addVirtual": "Добавить виртуальный дисплей",
  "conn.sameDevice": "Это ваш собственный рабочий стол. Выберите другой компьютер в меню Доступа.",
  "conn.displayGone": "Этот дисплей больше не подключён.",
  "conn.needScreenPerm": "Разрешите запись экрана на компьютере, чтобы видеть его рабочий стол.",
  "conn.noDisplay": "К этому устройству не подключён дисплей.",
  "conn.activeOtherTab": "Этот дисплей открыт в другой вкладке.",
  "conn.noWebRTC": "Этот браузер не поддерживает WebRTC.",
  "conn.directionSwitched": "Управление переключено на другой рабочий стол.",
  "conn.lost": "Соединение потеряно.",
  "conn.sessionLocked": "Windows заблокирована. Разблокируйте её на компьютере или включите «Разблокировку».",
  "conn.reverseControl": "{name} сейчас управляет этим устройством. Переключение отключит его сеансы с этим устройством.",
  "conn.kept": "Текущее подключение сохранено.",
  "toolbar.aria": "Управление рабочим столом",
  "toolbar.pin": "Закрепить панель",
  "toolbar.pinTitle": "Закрепить панель (всегда видна)",
  "toolbar.unpinTitle": "Открепить панель (автоскрытие)",
  "toolbar.display": "Дисплей",
  "toolbar.displayTitle": "Дисплей и разрешение",
  "toolbar.stream": "Поток",
  "toolbar.streamTitle": "Поток и соединение",
  "toolbar.sound": "Звук",
  "toolbar.mute": "Выключить звук компьютера",
  "toolbar.unmute": "Включить звук компьютера",
  "toolbar.mouse": "Мышь",
  "toolbar.mouseAria": "Показать кнопки мыши",
  "toolbar.keys": "Клавиши",
  "toolbar.fullscreen": "Во весь экран",
  "toolbar.exitFullscreen": "Выйти из полноэкранного режима",
  "toolbar.fullscreenAria": "Полноэкранный режим",
  "toolbar.showControls": "Показать панель",
  "toolbar.remoteInput": "Ввод текста",
  "panel.displays": "Дисплеи",
  "panel.scale": "Масштаб",
  "panel.fit": "Вписать",
  "panel.actual": "1:1",
  "panel.openNewTab": "Открыть в новой вкладке",
  "panel.openNamedNewTab": "Открыть {name} в новой вкладке",
  "panel.removeVirtual": "Убрать виртуальный дисплей",
  "panel.addVirtualRow": "+ Добавить виртуальный дисплей",
  "panel.addingVirtualDriver": "Настройка виртуального дисплея… подтвердите запрос драйвера Windows, если он появится",
  "panel.addVirtualTitle": "Создать виртуальный дисплей под размер этого экрана",
  "panel.streamMode": "Режим",
  "panel.auto": "Максимум",
  "panel.dataSaver": "Экономия",
  "panel.streamModeDesc": "Чёткая картинка и максимальная плавность. «Экономия» расходует меньше трафика.",
  "panel.statsHud": "Статистика",
  "panel.off": "Выкл",
  "panel.on": "Вкл",
  "panel.sendCad": "Отправить Ctrl+Alt+Del",
  "sas.requiresUnlock": "Включите «Разблокировку» в программе Доступ на Windows, чтобы отправлять Ctrl+Alt+Del.",
  "panel.advanced": "Дополнительно и диагностика",
  "panel.codec": "Кодек",
  "panel.hdr": "HDR",
  "panel.swapCtrlCmd": "Поменять Ctrl / Cmd",
  "panel.automatic": "Автоматически",
  "panel.automaticCodec": "Автоматически ({codec})",
  "panel.relayFixAction": "Копировать запрос для ИИ",
  "panel.relayFixCopied": "Скопировано",
  "wol.section": "Выключенные устройства в этой сети",
  "wol.offline": "Не в сети",
  "wol.wake": "Разбудить",
  "time.justNow": "только что",
  "time.minAgo": "{n} мин назад",
  "time.hourAgo": "{n} ч назад",
  "time.dayAgo": "{n} дн назад",
  "wol.sentVia": "Сигнал пробуждения отправлен через {host}",
  "wol.failed": "Не удалось разбудить устройство",
  "panel.relayFixPrompt": "Объясни, почему программа удалённого рабочего стола «Доступ» на {host} подключается через ретранслятор Tailscale ({path}{detail}), и помоги перейти на прямое P2P-соединение.",
  "mode.retina": "Retina",
  "mode.retinaAria": "Масштаб Retina",
  "mode.retinaNote": "macOS использует масштаб 1× или 2×.",
  "mode.match": "Под мой экран",
  "mode.matchSize": "Под мой экран ({size})",
  "mode.matchedSize": "Подогнано ({size})",
  "mode.matchVirtualTitle": "Применить это разрешение к виртуальному дисплею",
  "mode.matchPhysicalTitle": "Изменить разрешение монитора на компьютере",
  "mode.restore": "Вернуть",
  "mode.useVirtual": "Использовать виртуальный дисплей",
  "mode.hostResolution": "Разрешение компьютера",
  "transfer.uploadFailed": "Не удалось отправить файл.",
  "transfer.networkError": "Сетевая ошибка при отправке.",
  "transfer.copiedOn": "Скопировано на {name}",
  "transfer.copy": "Копировать",
  "transfer.pasteTo": "Вставить на {name}",
  "transfer.paste": "Вставить",
  "transfer.downloadLabel": "Скачать «{name}» ({size})",
  "transfer.download": "Скачать",
  "transfer.fileCount": "Файлов: {count}",
  "transfer.queueAria": "Передача файлов",
  "transfer.queueTitle": "Передача (активно: {active})",
  "transfer.queueDone": "Передача",
  "transfer.collapse": "Свернуть",
  "transfer.expand": "Развернуть",
  "transfer.cancel": "Отмена",
  "transfer.cancelled": "Отменено",
  "transfer.emptyFolder": "В перетащенной папке нет файлов.",
  "transfer.savedToDownloads": "Сохранено в «Загрузки»",
  "transfer.savedToDesktop": "Сохранено на рабочий стол",
  "transfer.copiedToClipboard": "Скопировано в буфер обмена компьютера",
  "transfer.toastSavedDownloads": "Сохранено в «Загрузки» · {summary}",
  "transfer.toastSavedDesktop": "Сохранено на рабочий стол · {summary}",
  "transfer.toastCopiedClipboard": "Скопировано в буфер компьютера · {summary}",
  "transfer.savedToFolder": "Сохранено в {name}",
  "transfer.toastSavedFolder": "Сохранено в {name} · {summary}",
  "transfer.toastPastedInto": "Вставлено в {name} · {summary}",
  "transfer.toastPasteManual": "Скопировано в буфер компьютера — нажмите {shortcut}",
  "transfer.etaSeconds": "осталось {s} с",
  "transfer.etaMinutes": "осталось {m} мин {s} с",
  "transfer.folderProgress": "{name}/ ({done}/{total} файлов)",
  "transfer.multiProgress": "Объектов: {count} ({done}/{total} файлов)",
  "update.buttonAria": "Обновить компьютер",
  "update.buttonTitle": "Обновить программу на компьютере до v{version}",
  "update.panelTitle": "Новая версия",
  "update.action": "Обновить",
  "update.downloading": "Загрузка v{version}… {pct}%",
  "update.verifying": "Проверка обновления…",
  "update.installing": "Установка и перезапуск…",
  "update.reconnectingTitle": "Обновление до v{version}…",
  "update.reconnectingSub": "Переподключимся автоматически после перезапуска.",
  "update.completedToast": "Программа обновлена до v{version}",
  "update.failed": "Не удалось обновить программу.",
};

const listeners = new Set();
const currentLang = 'ru';

export function normalizeLanguage() {
  return currentLang;
}

export function detectBrowserLanguage() {
  return currentLang;
}

export function t(key, vars) {
  let text = Object.prototype.hasOwnProperty.call(BASE_DICT, key) ? BASE_DICT[key] : key;
  if (vars) {
    for (const [k, v] of Object.entries(vars)) {
      text = text.replaceAll('{' + k + '}', String(v));
    }
  }
  return text;
}

const appliedText = new WeakMap();
const appliedTitle = new WeakMap();
const appliedPlaceholder = new WeakMap();
const appliedAria = new WeakMap();

export function applyDomI18n(root = document) {
  for (const el of root.querySelectorAll('[data-i18n]')) {
    if (appliedText.has(el) && el.textContent !== appliedText.get(el)) continue;
    const next = t(el.dataset.i18n);
    el.textContent = next;
    appliedText.set(el, next);
  }
  for (const el of root.querySelectorAll('[data-i18n-title]')) {
    if (appliedTitle.has(el) && el.title !== appliedTitle.get(el)) continue;
    const next = t(el.dataset.i18nTitle);
    el.title = next;
    appliedTitle.set(el, next);
  }
  for (const el of root.querySelectorAll('[data-i18n-placeholder]')) {
    if (appliedPlaceholder.has(el) && el.placeholder !== appliedPlaceholder.get(el)) continue;
    const next = t(el.dataset.i18nPlaceholder);
    el.placeholder = next;
    appliedPlaceholder.set(el, next);
  }
  for (const el of root.querySelectorAll('[data-i18n-aria]')) {
    const cur = typeof el.getAttribute === 'function' ? el.getAttribute('aria-label') : undefined;
    if (appliedAria.has(el) && cur !== undefined && cur !== appliedAria.get(el)) continue;
    const next = t(el.dataset.i18nAria);
    el.setAttribute('aria-label', next);
    appliedAria.set(el, next);
  }
}

export function getLanguage() {
  return currentLang;
}

export function onLanguageChange(fn) {
  listeners.add(fn);
  return () => listeners.delete(fn);
}

export function setLocale() {
  return initLanguage();
}

export function initLanguage() {
  if (typeof document !== 'undefined') {
    document.documentElement.lang = currentLang;
    applyDomI18n(document);
  }
  return Promise.resolve(true);
}

export function localizeError(raw, code, status) {
  if (code === 'vdd-not-installed') {
    return 'Виртуальный дисплей ещё не установлен. Добавьте его в программе Доступ на Windows.';
  }
  if (code === 'reverse-control') {
    return 'Этим компьютером уже управляет другое устройство.';
  }
  const msg = typeof raw === 'string' ? raw.trim() : '';
  if (!msg) return status ? `Ошибка запроса (${status}).` : 'Не удалось отправить файл.';
  return msg;
}

export function localizeUnexpectedResponse(status) {
  return `Компьютер вернул неожиданный ответ (${status}).`;
}
