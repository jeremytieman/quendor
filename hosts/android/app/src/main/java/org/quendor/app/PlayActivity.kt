package org.quendor.app

import android.content.Intent
import android.graphics.Typeface
import android.net.Uri
import android.os.Bundle
import android.text.InputType
import android.view.KeyEvent
import android.view.View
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
    private lateinit var binding: ActivityPlayBinding
    private var appliedSeq = -1L
    private var dialog: AlertDialog? = null
    private var imeVisible = false

    private val openStory = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri == null) {
            return@registerForActivityResult
        }
        if (model.hasStory.value == true) {
            confirmReplace(uri)
        } else {
            beginOpen(uri)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        binding = ActivityPlayBinding.inflate(layoutInflater)
        setContentView(binding.root)
        binding.story.setText("", TextView.BufferType.EDITABLE)

        binding.openStory.setOnClickListener {
            openStory.launch(arrayOf("*/*"))
        }
        binding.send.setOnClickListener { sendCommand() }
        binding.command.setOnClickListener { playerAskedForKeyboard() }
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
            val nowVisible = insets.isVisible(WindowInsetsCompat.Type.ime())
            model.setImeHiddenByUser(
                CommandInput.noteImeVisibility(imeVisible, nowVisible, model.imeHiddenByUser()),
            )
            imeVisible = nowVisible
            if (nowVisible) {
                binding.storyScroll.post { scrollIfNearEnd() }
            }
            ViewCompat.onApplyWindowInsets(view, insets)
        }

        model.transcript.observe(this) { edit ->
            if (edit != null) {
                applyTranscript(edit)
                keepCommandIme()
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
            keepCommandIme()
        }
        // The field stays enabled while the core runs. Disabling it dismisses the IME.
        model.inputEnabled.observe(this) {
            keepCommandIme()
        }
        model.fixedPitch.observe(this) { fixed ->
            binding.story.typeface = if (fixed) Typeface.MONOSPACE else Typeface.SANS_SERIF
        }
        model.banner.observe(this) { message ->
            if (message.isNullOrEmpty()) {
                binding.banner.visibility = View.GONE
            } else {
                binding.banner.visibility = View.VISIBLE
                binding.banner.text = message
            }
        }
        model.prompt.observe(this) { prompt ->
            when (prompt) {
                null -> dismissPrompt()
                is PlayViewModel.Prompt.Save -> showSaveDialog(prompt.suggested)
                is PlayViewModel.Prompt.Restore -> showRestoreDialog(prompt.names)
            }
        }
    }

    override fun onResume() {
        super.onResume()
        keepCommandIme()
    }

    override fun onStop() {
        model.persist()
        super.onStop()
    }

    private fun confirmReplace(uri: Uri) {
        AlertDialog.Builder(this)
            .setTitle(R.string.replace_story_title)
            .setMessage(R.string.replace_story_message)
            .setPositiveButton(R.string.replace_story_confirm) { _, _ -> beginOpen(uri) }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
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
        appliedSeq = edit.seq
        binding.storyScroll.post { scrollIfNearEnd() }
    }

    override fun onDestroy() {
        // Drop listeners first so a rotation does not fail the opcode.
        dialog?.setOnCancelListener(null)
        dialog?.setOnDismissListener(null)
        dialog?.dismiss()
        dialog = null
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
        dialog = builder.create().also { it.show() }
    }

    private fun dismissPrompt() {
        dialog?.setOnCancelListener(null)
        dialog?.setOnDismissListener(null)
        dialog?.dismiss()
        dialog = null
    }

    private fun sendCommand() {
        if (model.inputEnabled.value != true) {
            keepCommandIme()
            return
        }
        val line = binding.command.text?.toString() ?: ""
        binding.command.text?.clear()
        model.submit(line)
        keepCommandIme()
    }

    private fun playerAskedForKeyboard() {
        model.setImeHiddenByUser(false)
        showCommandIme()
    }

    /** Show the keyboard unless the player closed it, or a dialog is up. */
    private fun keepCommandIme() {
        if (dialog != null) {
            return
        }
        if (!CommandInput.shouldShowIme(model.hasStory.value == true, model.imeHiddenByUser())) {
            return
        }
        if (binding.inputBar.visibility != View.VISIBLE) {
            return
        }
        showCommandIme()
    }

    private fun showCommandIme() {
        val field = binding.command
        field.requestFocus()
        WindowCompat.getInsetsController(window, field).show(WindowInsetsCompat.Type.ime())
    }

    private fun updateStatusVisibility() {
        val playing = model.hasStory.value == true
        val hasText = !binding.statusLeft.text.isNullOrEmpty() || !binding.statusRight.text.isNullOrEmpty()
        binding.statusBar.visibility = if (playing && hasText) View.VISIBLE else View.GONE
    }

    private fun scrollIfNearEnd() {
        val scroll = binding.storyScroll
        val child = binding.story
        val slack = scroll.height.coerceAtLeast(1)
        val distance = child.bottom - (scroll.scrollY + scroll.height)
        if (distance < slack * 2) {
            scroll.fullScroll(View.FOCUS_DOWN)
        }
    }
}
