#pragma once

#include <QByteArray>
#include <QString>

#ifdef TP_HAS_ORT
#include <onnxruntime_cxx_api.h>
#endif

QByteArray ortLoadModelBytes(const QString &path, const char *suffix);
bool ortEnsure();

#ifdef TP_HAS_ORT
Ort::SessionOptions ortSessionOpts();
#endif
