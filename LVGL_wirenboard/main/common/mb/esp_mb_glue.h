#pragma once

namespace panel {

class RegisterAccess;

void esp_mb_bind(RegisterAccess* access);

// false = broadcast (skip RegisterAccess; no reg_ok/reg_err).
bool esp_mb_begin_request();

void esp_mb_note_result(bool ok);

} // namespace panel