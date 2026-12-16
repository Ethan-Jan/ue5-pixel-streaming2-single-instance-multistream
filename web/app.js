function escapeHtml(value) {
  return String(value).replace(/[&<>"']/g, (c) => ({
    '&': '&amp;',
    '<': '&lt;',
    '>': '&gt;',
    '"': '&quot;',
    "'": '&#39;'
  }[c]));
}

export function playerUrl(streamId) {
  return `./player.html?StreamerId=${encodeURIComponent(streamId)}`;
}

export function sessionListHtml(streams) {
  return '<ul>' + streams.map((s) => {
    const description = s.description ? `<span class="desc">${escapeHtml(s.description)}</span>` : '';
    return `<li><a href="${escapeHtml(playerUrl(s.id))}">${escapeHtml(s.name || s.id)}</a> <span>(${escapeHtml(s.id)})</span>${description}</li>`;
  }).join('') + '</ul>';
}
