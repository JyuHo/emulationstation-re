// Compares the XML documents of Rust with pugixml, as the gamelists used it: the same changes must give the same
// file. Built with -DES_TESTS=ON, run with ctest.

#include "utils/RustText.h"
#include "utils/XmlDocument.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <pugixml/src/pugixml.hpp>
#include <random>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::string readFile(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string randomName()
	{
		return pick({ "game", "folder", "path", "name", "image", "scrap", "a:b", "\xC3\xA9" });
	}

	std::string randomText()
	{
		std::string text;
		for (size_t count = generator() % 4; count > 0; --count)
			text += pick({ "a", " ", "&", "<", ">", "\"", "'", "\n", "\r", "\t", "\x01", "\x1F", "\x7F", "\xC3\xA9", "\xFF", "&amp;", "]]>", "./x.zip" });
		return text;
	}

	void addRandomXml(std::string& xml, int depth)
	{
		for (size_t count = generator() % 4; count > 0; --count)
		{
			xml += pick({ "", "", "", "\n\t", " text ", "&lt;b&gt; &#233;", "<!-- x -->", "<!--a\r\n-->", "<!---->", "<?y z?>", "<![CDATA[a<b]]>", "<![CDATA[]]>", "a\r\nb", "&no;" });
			const std::string name = randomName();
			xml += "<" + name;
			for (size_t attributes = generator() % 3; attributes > 0; --attributes)
				xml += " " + pick({ "id", "name", "parentHash" }) + "=" + pick({ "'1'", "\"\"", "'a &amp; \"b\"'", "\"c\nd\"", "'4294967296'", "'-5000000000'", "'99999999999999999999'", "'-1'", "'0x1F'", "'true'", "'False'", "'Yes'" });
			if (generator() % 3 == 0)
				xml += pick({ "/>", " />" });
			else
			{
				xml += ">";
				if (depth < 4)
					addRandomXml(xml, depth + 1);
				xml += "</" + name + ">";
			}
		}
	}

	pugi::xml_node element(pugi::xml_node node)
	{
		while (node && node.type() != pugi::node_element)
			node = node.next_sibling();
		return node;
	}

	void compare(const Utils::Xml::Node& node, pugi::xml_node old, const std::string& data)
	{
		CHECK(static_cast<bool>(node) == static_cast<bool>(old), data);
		CHECK(node.name() == old.name() && node.text() == old.text().get(), data);

		const auto attributes = node.attributes();
		size_t count = 0;
		for (pugi::xml_attribute attribute : old.attributes())
		{
			CHECK(count < attributes.size() && attributes[count].first == attribute.name() && attributes[count].second == attribute.value(), data);
			++count;
		}
		CHECK(count == attributes.size(), data);
		CHECK(node.attribute("name") == old.attribute("name").value(), data);
		const std::string hash = node.attribute("parentHash");
		CHECK(es_xml_to_unsigned(Utils::RustText::view(hash)) == old.attribute("parentHash").as_uint(), data);
		CHECK(node.booleanAttribute("name") == old.attribute("name").as_bool(), data);
		CHECK(node.longAttribute("parentHash") == old.attribute("parentHash").as_llong(), data);
		CHECK(node.integerAttribute("parentHash") == old.attribute("parentHash").as_int(), data);

		CHECK(node.parent().name() == old.parent().name(), data);
		CHECK(node.startsWithElement() == (old.first_child().type() == pugi::node_element), data);

		Utils::Xml::Node child = node.firstChild();
		pugi::xml_node oldChild = element(old.first_child());
		for (; child && oldChild; child = child.next(), oldChild = element(oldChild.next_sibling()))
			compare(child, oldChild, data);
		CHECK(!child && !oldChild, data);
	}

	// Goes down to the same random element in both
	void choose(Utils::Xml::Node& node, pugi::xml_node& old)
	{
		while (generator() % 4 != 0)
		{
			Utils::Xml::Node child = node.firstChild();
			pugi::xml_node oldChild = element(old.first_child());
			for (size_t skip = generator() % 3; skip > 0 && child; --skip)
			{
				child = child.next();
				oldChild = element(oldChild.next_sibling());
			}
			if (!child)
				return;
			node = child;
			old = oldChild;
		}
	}

	void change(Utils::Xml::Node node, pugi::xml_node old)
	{
		const std::string name = randomName();
		const std::string text = randomText();
		switch (generator() % 9)
		{
		case 0:
			node.appendChild(name).setText(text);
			old.append_child(name.c_str()).text().set(text.c_str());
			break;
		case 1:
			node.prependChild(name).setText(text);
			old.prepend_child(name.c_str()).text().set(text.c_str());
			break;
		case 2:
			node.setText(text);
			old.text().set(text.c_str());
			break;
		case 3:
			node.addAttribute(name, text);
			old.append_attribute(name.c_str()).set_value(text.c_str());
			break;
		case 4:
			node.remove();
			old.parent().remove_child(old);
			break;
		case 5:
			node.setAttribute(name, text);
			if (!old.attribute(name.c_str()))
				old.append_attribute(name.c_str());
			old.attribute(name.c_str()).set_value(text.c_str());
			break;
		case 6:
			node.prependComment(text + "-" + name + "--" + text);
			old.prepend_child(pugi::node_comment).set_value((text + "-" + name + "--" + text).c_str());
			break;
		case 7:
		{
			// from another document
			Utils::Xml::Document other;
			pugi::xml_document oldOther;
			std::string xml = "<a>";
			std::string error;
			addRandomXml(xml, 2);
			xml += "</a><b>x</b>";
			CHECK(other.parse(xml, error) && oldOther.load_string(xml.c_str()), xml);
			node.appendCopy(other.root().firstChild());
			old.append_copy(oldOther.first_child());
			break;
		}
		default:
			node = node.child(name);
			old = old.child(name.c_str());
			CHECK(static_cast<bool>(node) == static_cast<bool>(old), name);
			node.remove();
			old.parent().remove_child(old);
		}
	}

	void testChanges(const std::string& folder)
	{
		const std::string source = folder + "/source.xml";
		const std::string path = folder + "/new.xml";
		const std::string oldPath = folder + "/old.xml";
		for (int i = 0; i < 30000; ++i)
		{
			std::string data = pick({ "", "<?xml version=\"1.0\"?>\n", "\xEF\xBB\xBF", "<?xml version=\"1.0\" encoding=\"latin1\"?>" }) + "<gameList>";
			addRandomXml(data, 0);
			data += "</gameList>";
			if (generator() % 10 == 0)
				data.resize(generator() % data.size());

			Utils::Xml::Document document;
			pugi::xml_document old;
			std::string error;
			bool success = false;
			pugi::xml_parse_result result;
			if (generator() % 2)
			{
				std::ofstream(source, std::ios::binary) << data;
				const bool comments = generator() % 2;
				success = document.read(source, error, comments);
				result = old.load_file(source.c_str(), pugi::parse_default | (comments ? pugi::parse_comments : 0));
			}
			else
			{
				success = document.parse(data, error);
				result = old.load_string(data.c_str());
			}
			CHECK(success == static_cast<bool>(result) && success == error.empty(), data);
			if (!success)
				continue;

			compare(document.root(), old, data);
			for (size_t count = generator() % 6; count > 0; --count)
			{
				Utils::Xml::Node node = document.root().firstChild();
				pugi::xml_node oldNode = element(old.first_child());
				if (!node)
					break;
				choose(node, oldNode);
				change(node, oldNode);
			}
			compare(document.root(), old, data);
			const std::string indentation = pick({ "\t", "  ", "" });
			CHECK(document.save(path, i % 50 != 0, indentation) && old.save_file(oldPath.c_str(), indentation.c_str()), data);
			CHECK(readFile(path) == readFile(oldPath), data + " / " + readFile(path) + " / " + readFile(oldPath));
		}
	}

	// Damaged files have the games that come before the error, as with pugixml
	void testDamaged()
	{
		std::string data = "<gameList>";
		for (int i = 0; i < 20; ++i)
			data += "<game><path>./" + std::to_string(i) + ".zip</path></game>";
		for (size_t length = 0; length < data.size(); ++length)
		{
			Utils::Xml::Document document;
			pugi::xml_document old;
			std::string error;
			CHECK(!document.parse(data.substr(0, length), error) && !error.empty(), data.substr(0, length));
			old.load_string(data.substr(0, length).c_str());

			std::vector<std::string> paths;
			std::vector<std::string> oldPaths;
			for (auto game = document.root().child("gameList").firstChild(); game; game = game.next())
				if (game.child("path") && !game.child("path").text().empty())
					paths.push_back(game.child("path").text());
			for (pugi::xml_node game : old.child("gameList").children())
				if (game.child("path") && *game.child("path").text().get())
					oldPaths.emplace_back(game.child("path").text().get());
			CHECK(paths == oldPaths, data.substr(0, length));
		}
	}

	void testFiles(const std::string& folder)
	{
		Utils::Xml::Document document;
		std::string error;
		CHECK(!document.read(folder + "/none.xml", error) && !document.root().firstChild(), error);
		CHECK(!document.save(folder + "/none/new.xml"), folder);

		// no element: nothing to read, and nothing to change
		Utils::Xml::Node none = document.root().child("none");
		none.setText("x");
		none.addAttribute("x", "y");
		CHECK(!none.appendChild("x") && !none.firstChild() && !none.next() && none.name().empty() && none.text().empty() && none.attributes().empty(), "none");
		none.remove();

		// the rights of a file stay the same
		const std::string path = folder + "/rights.xml";
		document.root().appendChild("gameList");
		CHECK(document.save(path) && chmod(path.c_str(), 0664) == 0 && document.save(path), path);
		struct stat info{};
		CHECK(stat(path.c_str(), &info) == 0 && (info.st_mode & 0777) == 0664, path);
	}

	void showSpeed(const std::string& folder)
	{
		const std::string path = folder + "/speed.xml";
		{
			std::ofstream file(path);
			file << "<gameList>\n";
			for (int i = 0; i < 20000; ++i)
			{
				file << "\t<game id=\"" << i << "\">\n\t\t<path>./Game " << i << " (Europe).zip</path>\n\t\t<name>Game &amp; " << i << "</name>\n\t\t<desc>" << std::string(500, 'x') << "</desc>\n";
				for (const char* name : { "image", "video", "marquee", "thumbnail", "developer", "publisher", "genre", "rating" })
					file << "\t\t<" << name << ">./media/images/Game " << i << ".png</" << name << ">\n";
				file << "\t</game>\n";
			}
			file << "</gameList>\n";
		}
		const auto start = std::chrono::steady_clock::now();
		Utils::Xml::Document document;
		std::string error;
		size_t size = 0;
		CHECK(document.read(path, error), error);
		for (auto game = document.root().firstChild().firstChild(); game; game = game.next())
			for (auto child = game.firstChild(); child; child = child.next())
				size += child.name().size() + child.text().size();
		const auto middle = std::chrono::steady_clock::now();
		pugi::xml_document old;
		old.load_file(path.c_str());
		for (auto game : old.first_child().children())
			for (auto child : game.children())
				size -= std::string(child.name()).size() + std::string(child.text().get()).size();
		const auto end = std::chrono::steady_clock::now();
		CHECK(size == 0, path);
		CHECK(document.save(path, true), path);
		const auto saved = std::chrono::steady_clock::now();
		old.save_file(path.c_str());
		const auto oldSaved = std::chrono::steady_clock::now();
		const auto ms = [](auto time)
		{ return static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(time).count()); };
		std::printf("20000 games: read in %d ms, pugixml %d ms; written in %d ms, pugixml %d ms\n", ms(middle - start), ms(end - middle), ms(saved - end), ms(oldSaved - saved));
	}
}   // namespace

int main()
{
	const std::string folder = (std::filesystem::temp_directory_path() / ("es-xml-tree-parity-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(folder);
	testChanges(folder);
	testDamaged();
	testFiles(folder);
	showSpeed(folder);
	std::filesystem::remove_all(folder);

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
