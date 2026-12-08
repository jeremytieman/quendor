package org.quendor.app

import java.io.File

/** Player-facing save names. Files stay inside the app's private saves directory. */
object SaveNames {
    private val allowed = Regex("[A-Za-z0-9][A-Za-z0-9._ -]{0,63}")

    fun sanitize(raw: String): String? {
        var name = raw.trim()
        if (name.isEmpty()) {
            return null
        }
        name = name.substringAfterLast('/').substringAfterLast('\\')
        if (!allowed.matches(name)) {
            return null
        }
        if (!name.endsWith(".ifzs") && !name.endsWith(".sav")) {
            if (name.length > 59) {
                return null
            }
            name += ".ifzs"
        }
        return name
    }

    fun list(dir: File): List<File> {
        val files = dir.listFiles() ?: return emptyList()
        return files
            .filter { file ->
                file.isFile && (file.name.endsWith(".ifzs") || file.name.endsWith(".sav"))
            }
            .sortedByDescending { it.lastModified() }
    }
}
