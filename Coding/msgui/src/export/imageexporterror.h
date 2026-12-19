#pragma once

enum class JImageExportError
{
	None,
	NoImage,
	CaptureFailed,
	InvalidTargetSize,
	ClipboardUnavailable,
	InvalidFileUrl,
	UnsupportedFormat,
	WriteFailed
};
