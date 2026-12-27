#pragma once
#ifndef ES_RUST_XML_H
#define ES_RUST_XML_H

// The part of es_rust.h for XML documents, see utils/XmlDocument.h.

#include "es_rust_text.h"

extern "C"
{
	// An XML document. A node is a number: 0 is the document itself, or no node as a result. The texts that
	// it gives are valid until it is changed, and only the elements are given as nodes
	struct EsXml;
	EsXml* es_xml_new();
	void es_xml_close(EsXml* document);
	bool es_xml_read(EsXml* document, EsText file, bool keepsComments, void* error, EsAppend append);   // has what comes before an error
	bool es_xml_parse(EsXml* document, EsText text, bool keepsComments, void* error, EsAppend append);
	bool es_xml_save(const EsXml* document, EsText file, bool isTemporary, EsText indentation);
	uint32_t es_xml_first_child(const EsXml* document, uint32_t parent);
	uint32_t es_xml_next(const EsXml* document, uint32_t node);
	uint32_t es_xml_parent(const EsXml* document, uint32_t node);
	bool es_xml_starts_with_element(const EsXml* document, uint32_t node);   // and not with a text
	uint32_t es_xml_child(const EsXml* document, uint32_t parent, EsText name);
	EsText es_xml_name(const EsXml* document, uint32_t node);
	EsText es_xml_text(const EsXml* document, uint32_t node);
	void es_xml_set_text(EsXml* document, uint32_t node, EsText text);
	bool es_xml_attribute(const EsXml* document, uint32_t node, EsText name, EsText* value);
	bool es_xml_attribute_at(const EsXml* document, uint32_t node, size_t index, EsText* name, EsText* value);
	uint32_t es_xml_to_unsigned(EsText text);
	int32_t es_xml_to_integer(EsText text);
	int64_t es_xml_to_long(EsText text);
	void es_xml_add_attribute(EsXml* document, uint32_t node, EsText name, EsText value);
	void es_xml_set_attribute(EsXml* document, uint32_t node, EsText name, EsText value);
	void es_xml_prepend_comment(EsXml* document, uint32_t parent, EsText text);
	uint32_t es_xml_append(EsXml* document, uint32_t parent, EsText name);
	uint32_t es_xml_prepend(EsXml* document, uint32_t parent, EsText name);
	uint32_t es_xml_append_copy(EsXml* document, uint32_t parent, const EsXml* other, uint32_t node);
	void es_xml_remove(EsXml* document, uint32_t node);
}

#endif   // ES_RUST_XML_H
