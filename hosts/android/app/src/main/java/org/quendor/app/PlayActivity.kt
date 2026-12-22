package org.quendor.app

import android.content.Intent
import android.graphics.Typeface
import android.net.Uri
import android.os.Bundle
import android.text.InputType
import android.text.Spannable
import android.text.SpannableStringBuilder
import android.text.style.BackgroundColorSpan
import android.text.style.ForegroundColorSpan
import android.text.style.StyleSpan
import android.text.style.TypefaceSpan
import android.view.KeyEvent
import android.view.View
import android.widget.Button
import android.widget.EditText
import android.widget.TextView
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import java.io.File
import org.quendor.app.databinding.ActivityPlayBinding

class PlayActivity : AppCompatActivity() {
    private val model: PlayViewModel by viewModels()
    private val navButtons = ArrayList<Pair<Button, Int>>()
    private lateinit var binding: ActivityPlayBinding
    private var appliedSeq = -1L
    private var dialog: AlertDialog? = null
    private var pickerOpen = false
    private var resumed = false
    private var imeVisible = false
    private var imeWanted = false
    private var pendingShow: CommandInput.ShowWhen? = null
    /** A dialog or the picker hid the keyboard. Ignore that hide until it is shown again. */
    private var ignoreHide = false
    private var seenStarts = 0
    private var createdWithState = false

    private val openCompanion = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        pickerOpen = false
        if (uri == null) {
            model.skipCompanion()
            restoreImeAfterOverlay()
            return@registerForActivityResult
        }
        model.openCompanion(uri)
    }

    private val openStory = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        pickerOpen = false
        val dialogFollows = uri != null && model.hasStory.value == true
        ignoreHide = CommandInput.ignoreHideAfterPicker(dialogFollows)
        if (uri == null) {
            restoreImeAfterOverlay()
            return@registerForActivityResult
        }
        if (dialogFollows) {
            confirmReplace(uri)
        } else {
            beginOpen(uri)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // targetSdk 35 is edge-to-edge. Insets, not adjustResize, keep the
        // input and the latest text above the keyboard.
        WindowCompat.setDecorFitsSystemWindows(window, false)
        createdWithState = savedInstanceState != null
        if (savedInstanceState != null) {
            imeWanted = savedInstanceState.getBoolean(STATE_IME_VISIBLE)
            model.setImeHiddenByUser(savedInstanceState.getBoolean(STATE_IME_HIDDEN))
        }
        binding = ActivityPlayBinding.inflate(layoutInflater)
        setContentView(binding.root)
        binding.story.setText("", TextView.BufferType.EDITABLE)

        binding.openStory.setOnClickListener {
            pickerOpen = true
            ignoreHide = true
            pendingShow = null
            openStory.launch(arrayOf("*/*"))
        }
        binding.send.setOnClickListener { sendCommand() }
        binding.command.setOnClickListener { playerAskedForKeyboard() }
        binding.command.onPlayerBack = {
            if (resumed && !overlayUp() && binding.command.hasFocus()) {
                noteDismiss()
            }
        }
        binding.command.setOnEditorActionListener { _, actionId, event ->
            val consume = CommandInput.consumesEditorAction(
                actionId,
                event?.keyCode ?: KeyEvent.KEYCODE_UNKNOWN,
                event?.action ?: KeyEvent.ACTION_UP,
            )
            if (consume) {
                sendCommand()
            }
            consume
        }
        ViewCompat.setOnApplyWindowInsetsListener(binding.root) { view, insets ->
            val bottomBefore = view.paddingBottom
            CommandInput.applyRootInsets(view, insets)
            val nowVisible = insets.isVisible(WindowInsetsCompat.Type.ime())
            if (nowVisible) {
                ignoreHide = false
            }
            val playerDismiss = !ignoreHide && CommandInput.isPlayerDismiss(
                wasVisible = imeVisible,
                nowVisible = nowVisible,
                resumed = resumed && hasWindowFocus(),
                fieldFocused = binding.command.hasFocus(),
                overlayUp = overlayUp(),
            )
            if (playerDismiss) {
                noteDismiss()
            }
            val opened = nowVisible && !imeVisible
            val lifted = view.paddingBottom > bottomBefore
            imeVisible = nowVisible
            if (opened || lifted) {
                view.post { scrollIfNearEnd() }
            }
            WindowInsetsCompat.CONSUMED
        }
        ViewCompat.requestApplyInsets(binding.root)

        model.transcript.observe(this) { edit ->
            if (edit != null) {
                applyTranscript(edit)
            }
        }
        model.statusLeft.observe(this) {
            binding.statusLeft.text = it
            updateStatusVisibility()
        }
        model.statusRight.observe(this) {
            binding.statusRight.text = it
            updateStatusVisibility()
        }
        model.hasStory.observe(this) { playing ->
            val story = if (playing) View.VISIBLE else View.GONE
            val empty = if (playing) View.GONE else View.VISIBLE
            binding.storyScroll.visibility = story
            binding.inputBar.visibility = story
            binding.emptyState.visibility = empty
            updateStatusVisibility()
        }
        // The field stays enabled while the core runs. Disabling it dismisses the IME.
        model.fixedPitch.observe(this) { fixed ->
            if ((model.storyVersion.value ?: 0) < 4) {
                binding.story.typeface = if (fixed) Typeface.MONOSPACE else Typeface.SANS_SERIF
            }
        }
        model.storyVersion.observe(this) {
            updateStatusVisibility()
            updateNavVisibility()
        }
        model.inputEnabled.observe(this) { updateNavVisibility() }
        model.lineTerminators.observe(this) { updateNavVisibility() }
        model.keyWait.observe(this) { updateNavVisibility() }
        model.prefillText.observe(this) { text ->
            if (!text.isNullOrEmpty() && binding.command.text.isNullOrEmpty()) {
                binding.command.setText(text)
                binding.command.setSelection(text.length)
            }
        }
        model.upperMarks.observe(this) { paintUpper() }
        model.upperText.observe(this) { text ->
            val lines = text.orEmpty()
            val show = StorySpans.upperVisible(lines.lineSequence().count { it.isNotEmpty() })
            binding.upperScroll.visibility = if (show) View.VISIBLE else View.GONE
            binding.upperWindow.text = lines.trimEnd()
            paintUpper()
        }
        installNavKeys()
        model.banner.observe(this) { message ->
            if (message.isNullOrEmpty()) {
                binding.banner.visibility = View.GONE
            } else {
                binding.banner.visibility = View.VISIBLE
                binding.banner.text = message
            }
        }
        model.askCompanion.observe(this) { ask ->
            if (ask == true) {
                showCompanionDialog()
            }
        }
        model.prompt.observe(this) { prompt ->
            when (prompt) {
                null -> dismissPrompt(restoreIme = !isFinishing && !isChangingConfigurations)
                is PlayViewModel.Prompt.Save -> showSaveDialog(prompt.suggested)
                is PlayViewModel.Prompt.Restore -> showRestoreDialog(prompt.names)
            }
        }
        model.storyStarts.observe(this) { count ->
            if (count <= seenStarts) {
                return@observe
            }
            val recreation = seenStarts == 0 && createdWithState
            seenStarts = count
            if (recreation) {
                if (imeWanted) {
                    requestIme(CommandInput.ShowWhen.Resume)
                }
                return@observe
            }
            model.setImeHiddenByUser(false)
            imeWanted = true
            requestIme(CommandInput.ShowWhen.GameStart)
        }
    }

    override fun onResume() {
        super.onResume()
        resumed = true
        // onPause always pauses audio. Resume it even when a dialog or picker
        // is still up; the keyboard guard below does not apply to playback.
        model.resumeAudio()
        if (pickerOpen || dialog != null) {
            return
        }
        val reason = pendingShow ?: CommandInput.ShowWhen.Resume
        pendingShow = null
        requestIme(reason)
    }

    override fun onPause() {
        resumed = false
        model.pauseAudio()
        super.onPause()
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        outState.putBoolean(
            STATE_IME_VISIBLE,
            CommandInput.savedImeVisible(
                wanted = imeWanted,
                fieldFocused = binding.command.hasFocus(),
                hiddenByUser = model.imeHiddenByUser(),
                dialogHolding = overlayUp(),
            ),
        )
        outState.putBoolean(STATE_IME_HIDDEN, model.imeHiddenByUser())
    }

    override fun onStop() {
        model.persist()
        super.onStop()
    }

    private fun showCompanionDialog() {
        showDialog(
            AlertDialog.Builder(this)
                .setTitle(R.string.companion_title)
                .setMessage(R.string.companion_message)
                .setPositiveButton(R.string.companion_pick) { _, _ ->
                    model.dismissCompanionPrompt()
                    pickerOpen = true
                    ignoreHide = true
                    openCompanion.launch(arrayOf("*/*"))
                }
                .setNegativeButton(R.string.companion_skip) { _, _ -> model.skipCompanion() },
        )
    }

    private fun confirmReplace(uri: Uri) {
        showDialog(
            AlertDialog.Builder(this)
                .setTitle(R.string.replace_story_title)
                .setMessage(R.string.replace_story_message)
                .setPositiveButton(R.string.replace_story_confirm) { _, _ -> beginOpen(uri) }
                .setNegativeButton(android.R.string.cancel, null),
        )
    }

    private fun beginOpen(uri: Uri) {
        try {
            contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION)
        } catch (_: SecurityException) {
            // The temporary grant is enough to read the file once.
        }
        model.openDocument(uri)
    }

    private fun applyTranscript(edit: TranscriptLog.Edit) {
        val view = binding.story
        val incremental = !edit.replaceAll && edit.seq == appliedSeq + 1 && view.editableText != null
        if (incremental) {
            val editable = view.editableText
            val drop = edit.drop.coerceAtMost(editable.length)
            if (drop > 0) {
                editable.delete(0, drop)
            }
            if (edit.append.isNotEmpty()) {
                view.append(edit.append)
            }
        } else {
            view.setText(edit.text, TextView.BufferType.EDITABLE)
        }
        applyStyleMarks(view)
        appliedSeq = edit.seq
        binding.storyScroll.post { scrollIfNearEnd() }
    }

    override fun onDestroy() {
        // Drop listeners first so a rotation does not fail the opcode.
        dismissPrompt()
        if (!isChangingConfigurations) {
            model.cancelPrompt()
        }
        super.onDestroy()
    }

    private fun showSaveDialog(suggested: String) {
        val input = EditText(this).apply {
            setText(suggested)
            setSelection(text.length)
            inputType = InputType.TYPE_CLASS_TEXT
            contentDescription = getString(R.string.save_name)
        }
        showDialog(
            AlertDialog.Builder(this)
                .setTitle(R.string.save_title)
                .setView(input)
                .setPositiveButton(R.string.save_confirm) { _, _ ->
                    confirmOverwrite(input.text?.toString().orEmpty())
                }
                .setNegativeButton(android.R.string.cancel) { _, _ -> model.completeSave(null) }
                .setOnCancelListener { model.completeSave(null) },
        )
    }

    private fun confirmOverwrite(raw: String) {
        val safe = SaveNames.sanitize(raw)
        if (safe == null) {
            model.showBanner(getString(R.string.save_name_rejected))
            showSaveDialog(raw)
            return
        }
        val file = File(model.savesDirectory(), safe)
        if (!file.exists()) {
            model.completeSave(safe)
            return
        }
        showDialog(
            AlertDialog.Builder(this)
                .setMessage(getString(R.string.save_replace, safe))
                .setPositiveButton(R.string.save_replace_yes) { _, _ -> model.completeSave(safe) }
                .setNegativeButton(android.R.string.cancel) { _, _ -> model.completeSave(null) }
                .setOnCancelListener { model.completeSave(null) },
        )
    }

    private fun showRestoreDialog(names: List<String>) {
        if (names.isEmpty()) {
            showDialog(
                AlertDialog.Builder(this)
                    .setMessage(R.string.restore_empty)
                    .setPositiveButton(android.R.string.ok) { _, _ -> model.completeRestore(null) }
                    .setOnCancelListener { model.completeRestore(null) },
            )
            return
        }
        showDialog(
            AlertDialog.Builder(this)
                .setTitle(R.string.restore_title)
                .setItems(names.toTypedArray()) { _, which -> model.completeRestore(names[which]) }
                .setNegativeButton(android.R.string.cancel) { _, _ -> model.completeRestore(null) }
                .setOnCancelListener { model.completeRestore(null) },
        )
    }

    private fun showDialog(builder: AlertDialog.Builder) {
        dismissPrompt()
        ignoreHide = true
        val created = builder.create()
        created.setOnDismissListener {
            if (dialog === created) {
                dialog = null
                restoreImeAfterOverlay()
            }
        }
        dialog = created
        created.show()
    }

    private fun dismissPrompt(restoreIme: Boolean = false) {
        val current = dialog ?: return
        dialog = null
        current.setOnCancelListener(null)
        current.setOnDismissListener(null)
        current.dismiss()
        if (restoreIme) {
            restoreImeAfterOverlay()
        }
    }

    private fun restoreImeAfterOverlay() {
        val reason = pendingShow ?: CommandInput.ShowWhen.OverlayReturn
        pendingShow = null
        requestIme(reason)
    }

    private fun sendCommand() {
        if (model.inputEnabled.value != true && !model.hasKeyWait() && !model.hasLineWait()) {
            return
        }
        val line = binding.command.text?.toString() ?: ""
        binding.command.text?.clear()
        model.submit(line)
    }

    private fun playerAskedForKeyboard() {
        model.setImeHiddenByUser(false)
        imeWanted = true
        requestIme(CommandInput.ShowWhen.FieldTap)
    }

    private fun noteDismiss() {
        imeWanted = false
        model.setImeHiddenByUser(true)
    }

    private fun overlayUp(): Boolean = dialog != null || pickerOpen

    /** Show the keyboard only for [reason], and only when it is currently hidden. */
    private fun requestIme(reason: CommandInput.ShowWhen) {
        if (binding.inputBar.visibility != View.VISIBLE) {
            return
        }
        if (!CommandInput.shouldRequestIme(
                playing = model.hasStory.value == true,
                hiddenByUser = model.imeHiddenByUser(),
                reason = reason,
                wasVisible = imeWanted,
                currentlyVisible = imeVisible,
            )
        ) {
            return
        }
        imeWanted = true
        if (!resumed || overlayUp()) {
            if (CommandInput.shouldStashShow(resumed)) {
                pendingShow = reason
            }
            return
        }
        val field = binding.command
        if (!field.hasFocus()) {
            field.requestFocus()
        }
        WindowCompat.getInsetsController(window, field).show(WindowInsetsCompat.Type.ime())
    }

    private fun updateStatusVisibility() {
        val playing = model.hasStory.value == true
        val hasText = !binding.statusLeft.text.isNullOrEmpty() || !binding.statusRight.text.isNullOrEmpty()
        val version = model.storyVersion.value ?: 0
        binding.statusBar.visibility =
            if (playing && StorySpans.statusVisible(version, hasText)) View.VISIBLE else View.GONE
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.action == KeyEvent.ACTION_DOWN && model.hasKeyWait()) {
            val zscii = ZsciiKeys.from(event.keyCode, event.unicodeChar)
            if (zscii > 0) {
                model.postKey(zscii)
                return true
            }
        }
        if (event.action == KeyEvent.ACTION_DOWN && (model.storyVersion.value ?: 0) >= 5) {
            val zscii = ZsciiKeys.from(event.keyCode, event.unicodeChar)
            val listed = ZsciiKeys.isListedTerminator(zscii, model.lineTerminators.value.orEmpty())
            if (ZsciiKeys.isNavigation(zscii) && listed &&
                (model.inputEnabled.value == true || model.hasLineWait())
            ) {
                sendTerminator(zscii)
                return true
            }
        }
        return super.dispatchKeyEvent(event)
    }

    private fun installNavKeys() {
        val specs = listOf(
            getString(R.string.nav_up) to 129,
            getString(R.string.nav_down) to 130,
            getString(R.string.nav_left) to 131,
            getString(R.string.nav_right) to 132,
        ) + (0 until 12).map { index -> "F${index + 1}" to ZsciiKeys.functionKey(index) } + listOf(
            getString(R.string.nav_enter) to 13,
            getString(R.string.nav_esc) to 27,
        )
        for ((label, code) in specs) {
            val button = Button(this)
            button.text = label
            button.isAllCaps = false
            button.visibility = View.GONE
            // Same as Send: a tap must not take focus from the command field.
            button.isFocusable = false
            button.isFocusableInTouchMode = false
            button.setOnClickListener { pressNav(code) }
            navButtons.add(button to code)
            binding.navKeys.addView(button)
        }
        updateNavVisibility()
    }

    private fun updateNavVisibility() {
        val version = model.storyVersion.value ?: 0
        val lineWait = model.inputEnabled.value == true || model.hasLineWait()
        val keyWait = model.keyWait.value == true || model.hasKeyWait()
        val terms = model.lineTerminators.value.orEmpty()
        var any = false
        for ((button, code) in navButtons) {
            val show = ZsciiKeys.showNavButton(code, version, lineWait, keyWait, terms)
            button.visibility = if (show) View.VISIBLE else View.GONE
            any = any || show
        }
        binding.navScroll.visibility = if (any) View.VISIBLE else View.GONE
    }

    private fun pressNav(zscii: Int) {
        if (model.keyWait.value == true || model.hasKeyWait()) {
            model.postKey(ZsciiKeys.readCharZscii(zscii))
            return
        }
        sendTerminator(zscii)
    }

    private fun sendTerminator(zscii: Int) {
        val line = binding.command.text?.toString() ?: ""
        binding.command.text?.clear()
        model.submitTerminated(line, zscii)
    }

    private fun paintUpper() {
        val raw = binding.upperWindow.text?.toString() ?: return
        val builder = SpannableStringBuilder(raw)
        applyMarks(builder, model.upperMarks.value.orEmpty())
        binding.upperWindow.text = builder
    }

    private fun applyStyleMarks(view: TextView) {
        val editable = view.editableText ?: return
        val marks = model.consumeMarks()
        for (mark in marks) {
            val start = mark.start.coerceIn(0, editable.length)
            val end = mark.end.coerceIn(start, editable.length)
            if (end <= start) {
                continue
            }
            if (mark.style and 2 != 0) {
                editable.setSpan(StyleSpan(Typeface.BOLD), start, end, 0)
            }
            if (mark.style and 4 != 0) {
                editable.setSpan(StyleSpan(Typeface.ITALIC), start, end, 0)
            }
            if (mark.style and 1 != 0) {
                editable.setSpan(BackgroundColorSpan(0xFF3A3A32.toInt()), start, end, 0)
            }
            if (mark.style and 8 != 0) {
                editable.setSpan(TypefaceSpan("monospace"), start, end, 0)
            }
            applyColour(editable, mark)
        }
    }

    private fun applyMarks(text: Spannable, marks: List<StorySpans.Mark>) {
        for (mark in marks) {
            val start = mark.start.coerceIn(0, text.length)
            val end = mark.end.coerceIn(start, text.length)
            if (end <= start) {
                continue
            }
            if (mark.style and 2 != 0) {
                text.setSpan(StyleSpan(Typeface.BOLD), start, end, 0)
            }
            if (mark.style and 4 != 0) {
                text.setSpan(StyleSpan(Typeface.ITALIC), start, end, 0)
            }
            if (mark.style and 1 != 0) {
                text.setSpan(BackgroundColorSpan(0xFF3A3A32.toInt()), start, end, 0)
            }
            if (mark.style and 8 != 0) {
                text.setSpan(TypefaceSpan("monospace"), start, end, 0)
            }
            applyColour(text, mark)
        }
    }

    private fun applyColour(text: Spannable, mark: StorySpans.Mark) {
        val start = mark.start.coerceIn(0, text.length)
        val end = mark.end.coerceIn(start, text.length)
        if (end <= start) {
            return
        }
        val fgCode = StorySpans.foreground(mark.style)
        val bgCode = StorySpans.background(mark.style)
        if (StorySpans.paintsForeground(fgCode)) {
            text.setSpan(ForegroundColorSpan(StorySpans.argb(fgCode)), start, end, 0)
        }
        if (StorySpans.paintsBackground(bgCode)) {
            text.setSpan(BackgroundColorSpan(StorySpans.argb(bgCode)), start, end, 0)
        }
    }

    private fun scrollIfNearEnd() {
        val scroll = binding.storyScroll
        val child = binding.story
        if (CommandInput.isTranscriptNearEnd(scroll.scrollY, scroll.height, child.bottom)) {
            CommandInput.scrollTranscriptToEnd(scroll)
        }
    }

    companion object {
        private const val STATE_IME_VISIBLE = "imeVisible"
        private const val STATE_IME_HIDDEN = "imeHidden"
    }
}
