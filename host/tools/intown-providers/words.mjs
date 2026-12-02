export function countWords(str) {
  if (!str) return 0
  const trimmed = str.trim()
  if (!trimmed) return 0
  return trimmed.split(/\s+/).length
}
