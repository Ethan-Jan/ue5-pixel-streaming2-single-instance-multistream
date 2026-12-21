// 入口页渲染逻辑：把 sessions.json 的工位槽位转成官方播放器的链接列表。
// 槽位名/描述来自配置，必须转义后再写进 HTML。
function escapeHtml(value) {
  return String(value).replace(/[&<>"']/g, (c) => ({
    '&': '&amp;',
    '<': '&lt;',
    '>': '&gt;',
    '"': '&quot;',
    "'": '&#39;'
  }[c]));
}

// 官方前端通过 URL 参数 StreamerId 订阅指定 streamer；编码后防止特殊字符破坏 URL。
export function playerUrl(streamId) {
  return `./player.html?StreamerId=${encodeURIComponent(streamId)}`;
}

// 每个工位一条链接；括号里显示 StreamId，便于一人一路的人工约定。
export function sessionListHtml(streams) {
  return '<ul>' + streams.map((s) => {
    const description = s.description ? `<span class="desc">${escapeHtml(s.description)}</span>` : '';
    return `<li><a href="${escapeHtml(playerUrl(s.id))}">${escapeHtml(s.name || s.id)}</a> <span>(${escapeHtml(s.id)})</span>${description}</li>`;
  }).join('') + '</ul>';
}
