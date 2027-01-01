#pragma once
#ifndef ES_RUST_FILE_PROPERTIES_H
#define ES_RUST_FILE_PROPERTIES_H

// Bindable properties of games and folders, and their parent bindable (es-utils/src/file_properties.rs).
// C++ gives the values and the links of its objects through EsFilePropertiesHost; Rust decides what a
// property is worth. Handles are opaque to Rust and are passed back unchanged.

#include "es_rust_text.h"

extern "C"
{
	enum EsFilePropertyKind : uint8_t
	{
		ES_FILE_PROPERTY_STRING,   // the text was given to append
		ES_FILE_PROPERTY_PATH,     // the path was given to append
		ES_FILE_PROPERTY_INT,
		ES_FILE_PROPERTY_FLOAT,
		ES_FILE_PROPERTY_BOOL,
		ES_FILE_PROPERTY_BINDABLE,   // `bindable`, which can be null
		ES_FILE_PROPERTY_NULL
	};

	// Result of a property lookup. A text or path is only given to `append` during the call.
	struct EsFileProperty
	{
		uint8_t kind;   // EsFilePropertyKind
		int32_t integer;
		double number;
		bool boolean;
		void* bindable;   // IBindable*, when kind is BINDABLE
	};

	// FileType of FileData.h
	enum EsFileType : uint8_t
	{
		ES_FILE_TYPE_GAME = 1,
		ES_FILE_TYPE_FOLDER = 2,
		ES_FILE_TYPE_PLACEHOLDER = 3
	};

	// Boolean properties of a file, for EsFilePropertiesHost::flag
	enum EsFileFlag : uint8_t
	{
		ES_FILE_FLAG_FAVORITE,
		ES_FILE_FLAG_HIDDEN,
		ES_FILE_FLAG_KID_GAME,
		ES_FILE_FLAG_LIGHT_GUN,
		ES_FILE_FLAG_WHEEL,
		ES_FILE_FLAG_TRACKBALL,
		ES_FILE_FLAG_SPINNER,
		ES_FILE_FLAG_CHEEVOS,
		ES_FILE_FLAG_REMOTE,
		ES_FILE_FLAG_KEYBOARD_MAPPING
	};

	// Media paths of a file, for EsFilePropertiesHost::mediaPath
	enum EsFileMedia : uint8_t
	{
		ES_FILE_MEDIA_IMAGE,
		ES_FILE_MEDIA_THUMBNAIL,   // FileData::getThumbnailPath(false)
		ES_FILE_MEDIA_VIDEO,
		ES_FILE_MEDIA_MARQUEE
	};

	// Names that GameNameFormatter gives, for EsFilePropertiesHost::displayName
	enum EsFileDisplayName : uint8_t
	{
		ES_FILE_DISPLAY_NAME_FULL,          // getDisplayName(file)
		ES_FILE_DISPLAY_NAME_NO_FAVORITE,   // getDisplayName(file, false, false)
		ES_FILE_DISPLAY_NAME_NO_TAGS        // getDisplayName(file, false, false, false)
	};

	typedef void (*EsFileChildrenAdd)(void* out, void* child);

	// What the rules need from C++. A callback only uses its handles during the call and appends its text
	// before returning; it keeps neither `out` nor `append`. A text passed in is only valid during the call.
	// The results are the same: es_file_property copies a string or path to `append` before it returns, so
	// C++ never keeps a pointer given by Rust.
	struct EsFilePropertiesHost
	{
		void* context;   // given back to every callback

		// Texts and values of a file
		void (*name)(void* context, void* file, void* out, EsAppend append);
		void (*path)(void* context, void* file, void* out, EsAppend append);
		void (*genre)(void* context, void* file, void* out, EsAppend append);
		void (*mediaPath)(void* context, void* file, uint8_t media, void* out, EsAppend append);
		void (*displayName)(void* context, void* file, uint8_t name, void* out, EsAppend append);
		void (*systemFullName)(void* context, void* system, void* out, EsAppend append);
		bool (*flag)(void* context, void* file, uint8_t flag);

		// MetaDataList of the file. `metadataType` is a MetaDataType (its numbers are those of MetaData.h).
		bool (*metadataExists)(void* context, void* file, EsText key);
		void (*metadataValue)(void* context, void* file, EsText key, void* out, EsAppend append);
		uint8_t (*metadataType)(void* context, void* file, EsText key);

		// Settings, the disk, dates and save states
		bool (*preloadMedias)(void* context);
		bool (*exists)(void* context, EsText path);
		int64_t (*toTime)(void* context, EsText text);   // Utils::Time::DateTime(text).getTime()
		void (*formatTime)(void* context, int64_t time, EsText format, void* out, EsAppend append);
		bool (*saveStateEnabled)(void* context, void* file);
		bool (*saveStateExists)(void* context, void* file);

		// The tree, its folders and its systems. Handles are the ones of the host, given back unchanged.
		uint8_t (*fileType)(void* context, void* file);     // FileType
		void* (*parent)(void* context, void* file);         // FolderData*, or null
		void* (*system)(void* context, void* file);         // SystemData*, or null
		void* (*sourceSystem)(void* context, void* file);   // getSourceFileData()->getSystem()
		bool (*isCollection)(void* context, void* system);
		bool (*isGroupChild)(void* context, void* system);
		bool (*isGroup)(void* context, void* system);
		void* (*parentGroup)(void* context, void* system);   // getParentGroupSystem()
		void (*folderViewMode)(void* context, void* system, void* out, EsAppend append);
		void* (*rootFolder)(void* context, void* system);
		void* (*systemBindable)(void* context, void* system);   // IBindable* of the system
		size_t (*folderChildCount)(void* context, void* folder);
		void (*folderChildren)(void* context, void* folder, void* out, EsFileChildrenAdd add);
		bool (*folderUniqueGame)(void* context, void* folder);       // findUniqueGameForFolder() != nullptr
		bool (*folderVirtualDisplay)(void* context, void* folder);   // isVirtualFolderDisplay()
		void (*breadcrumb)(void* context, void* folder, void* out, EsAppend append);
	};

	// What a file has for this property name. Texts and paths are given to `append(out, ...)`.
	EsFileProperty es_file_property(const EsFilePropertiesHost* host, void* file, EsText name, void* out, EsAppend append);

	// The parent that bindings follow (IBindable*), or null.
	void* es_file_bindable_parent(const EsFilePropertiesHost* host, void* file);
}

#endif   // ES_RUST_FILE_PROPERTIES_H
