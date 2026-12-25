// The merging is in Rust: rust/es-utils/src/system_config.rs
#include "SystemConfigMerge.h"
#include "es_rust.h"

void SystemConfigFile::merge(Utils::Xml::Node& systems, const Utils::Xml::Node& additional)
{
	if (systems && additional)
		es_systems_merge(systems.document(), systems.index(), additional.document(), additional.index());
}
