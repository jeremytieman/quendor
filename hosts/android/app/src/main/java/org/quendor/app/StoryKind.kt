package org.quendor.app

/** Content sniffing and companion names. No Android storage calls here. */
object StoryKind {
    fun looksLikeBlorb(bytes: ByteArray): Boolean {
        if (bytes.size < 12) {
            return false
        }
        return bytes[0] == 'F'.code.toByte() &&
            bytes[1] == 'O'.code.toByte() &&
            bytes[2] == 'R'.code.toByte() &&
            bytes[3] == 'M'.code.toByte() &&
            bytes[8] == 'I'.code.toByte() &&
            bytes[9] == 'F'.code.toByte() &&
            bytes[10] == 'R'.code.toByte() &&
            bytes[11] == 'S'.code.toByte()
    }

    fun looksLikeStory(bytes: ByteArray): Boolean {
        if (bytes.isEmpty()) {
            return false
        }
        val version = bytes[0].toInt() and 0xFF
        return version in 1..8
    }

    /** Sibling resource names for `BeyondZo.z5` → `BeyondZo.blb`, `.blorb`, `.zblorb`, `.zlb`. */
    fun companionNames(displayName: String): List<String> {
        val dot = displayName.lastIndexOf('.')
        val stem = if (dot > 0) displayName.substring(0, dot) else displayName
        if (stem.isEmpty()) {
            return emptyList()
        }
        return listOf("$stem.blb", "$stem.blorb", "$stem.zblorb", "$stem.zlb")
    }

    fun siblingDocumentId(documentId: String, siblingName: String): String? {
        val slash = documentId.lastIndexOf('/')
        if (slash < 0) {
            val colon = documentId.lastIndexOf(':')
            if (colon < 0) {
                return null
            }
            return documentId.substring(0, colon + 1) + siblingName
        }
        return documentId.substring(0, slash + 1) + siblingName
    }
}
