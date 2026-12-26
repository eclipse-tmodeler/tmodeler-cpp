/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#pragma once

#include <field/media/DocField.h>
#include <model/TModel.h>

/** Les modèles des essais de `TMirror` : trois applications, `src`, `a` et `b`, chacune avec sa base. */
namespace samples {

using namespace ai::tambo::tmodeler;

/** Les types de colonnes courants. */
template <class T>
class MirrorBase : public TModel<T> {
    TM_SCHEMA_BASE(&(TModel<T>::clazz()), MirrorBase, "", TF(label), TF(qty), TF(score), TF(flag), TF(payload), TF(doc))
    TextField label;
    IntField qty = IntField().defaults(0);
    FloatField score;
    BoolField flag = BoolField().defaults(true);
    JsonField payload;
    DocField doc;
};

/** L'utilisateur de chaque application cite les médias de la même application. */
template <class T, class M>
class CommonUserBase : public TModel<T> {
    TM_SCHEMA_BASE(&(TModel<T>::clazz()), CommonUserBase, "", TF(name), TF(pic), TF(photos))
    TextField name;
    ModelField<M> pic;
    ListField<M> photos;
};

/** Même base que MirrorSame : la copie se fait par une seule requête. */
class MirrorSrc : public MirrorBase<MirrorSrc> { TM_SCHEMA_EXPLICIT(TMSuper(MirrorBase), MirrorSrc, "ai.tambo.tmodeler.appsample.mirror.src") };
class MirrorSame : public MirrorBase<MirrorSame> { TM_SCHEMA_EXPLICIT(TMSuper(MirrorBase), MirrorSame, "ai.tambo.tmodeler.appsample.mirror.src") };
class MirrorDstA : public MirrorBase<MirrorDstA> { TM_SCHEMA_EXPLICIT(TMSuper(MirrorBase), MirrorDstA, "ai.tambo.tmodeler.appsample.mirror.a") };
class MirrorDstB : public MirrorBase<MirrorDstB> { TM_SCHEMA_EXPLICIT(TMSuper(MirrorBase), MirrorDstB, "ai.tambo.tmodeler.appsample.mirror.b") };

/** Une colonne de plus que les autres. */
class MirrorOdd : public MirrorBase<MirrorOdd> {
    TM_SCHEMA_EXPLICIT(TMSuper(MirrorBase), MirrorOdd, "ai.tambo.tmodeler.appsample.mirror.a", TF(extra))
    TextField extra;
};

class MirrorOwner : public TModel<MirrorOwner> {
    TM_SCHEMA(MirrorOwner, "ai.tambo.tmodeler.appsample.mirror.src", TF(name))
    TextField name;
};

class MirrorLinked : public TModel<MirrorLinked> {
    TM_SCHEMA(MirrorLinked, "ai.tambo.tmodeler.appsample.mirror.src", TF(title), TF(owner))
    TextField title;
    ModelField<MirrorOwner> owner;
};

class MirrorLinkedCopy : public TModel<MirrorLinkedCopy> {
    TM_SCHEMA(MirrorLinkedCopy, "ai.tambo.tmodeler.appsample.mirror.src", TF(title), TF(owner))
    TextField title;
    ModelField<MirrorOwner> owner;
};

class CMedia : public MirrorBase<CMedia> { TM_SCHEMA_EXPLICIT(TMSuper(MirrorBase), CMedia, "ai.tambo.tmodeler.appsample.mirror.src") };
class CMediaA : public MirrorBase<CMediaA> { TM_SCHEMA_EXPLICIT(TMSuper(MirrorBase), CMediaA, "ai.tambo.tmodeler.appsample.mirror.a") };
class CMediaB : public MirrorBase<CMediaB> { TM_SCHEMA_EXPLICIT(TMSuper(MirrorBase), CMediaB, "ai.tambo.tmodeler.appsample.mirror.b") };

class CUser : public CommonUserBase<CUser, CMedia> { TM_SCHEMA_EXPLICIT(TMSuper(CommonUserBase), CUser, "ai.tambo.tmodeler.appsample.mirror.src") };
class CUserA : public CommonUserBase<CUserA, CMediaA> { TM_SCHEMA_EXPLICIT(TMSuper(CommonUserBase), CUserA, "ai.tambo.tmodeler.appsample.mirror.a") };
class CUserB : public CommonUserBase<CUserB, CMediaB> { TM_SCHEMA_EXPLICIT(TMSuper(CommonUserBase), CUserB, "ai.tambo.tmodeler.appsample.mirror.b") };

} // namespace samples
