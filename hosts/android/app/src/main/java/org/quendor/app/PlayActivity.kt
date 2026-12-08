package org.quendor.app

import android.content.Intent
import android.graphics.Typeface
import android.net.Uri
import android.os.Bundle
import android.view.KeyEvent
import android.view.View
import android.view.inputmethod.EditorInfo
import android.widget.TextView
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import org.quendor.app.databinding.ActivityPlayBinding

class PlayActivity : AppCompatActivity() {
    private val model: PlayViewModel by viewModels()
    private lateinit var binding: ActivityPlayBinding
    private var appliedSeq = -1L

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
        binding.command.setOnEditorActionListener { _, actionId, event ->
            val enter = event != null &&
                event.keyCode == KeyEvent.KEYCODE_ENTER &&
                event.action == KeyEvent.ACTION_DOWN
            if (actionId == EditorInfo.IME_ACTION_SEND ||
                actionId == EditorInfo.IME_ACTION_DONE ||
                enter
            ) {
                sendCommand()
                true
            } else {
                false
            }
        }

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
        model.inputEnabled.observe(this) { enabled ->
            val on = enabled == true
            binding.command.isEnabled = on
            binding.send.isEnabled = on
            if (on) {
                binding.command.requestFocus()
            }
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

    private fun sendCommand() {
        if (model.inputEnabled.value != true) {
            return
        }
        val line = binding.command.text?.toString() ?: ""
        binding.command.text?.clear()
        model.submit(line)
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
