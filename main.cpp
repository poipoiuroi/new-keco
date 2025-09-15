#include "include.h"

struct file_data
{
	std::string date;
	std::string name;
	std::string url;
	std::uint64_t size = 0;
};

static const std::regex URL_RE(R"(^https://([a-zA-Z0-9.-]+)/([a-zA-Z0-9_-]+)/user/([a-zA-Z0-9_-]+))", std::regex::optimize);

void mode_1(const std::string& url)
{
	net client;

	std::smatch m;
	if(!std::regex_search(url, m, URL_RE)) return;

	std::string domain = m[1].str();
	std::string service = m[2].str();
	std::string userid = m[3].str();
	if(domain.empty() || service.empty() || userid.empty()) return;

	client._headers.push_back("Accept: text/css");

	std::string profile_url = "https://" + domain + "/api/v1/" + service + "/user/" + userid + "/profile";

	std::vector<uint8_t> buffer;
	if(!client.get_buffer(profile_url, buffer))
	{
		std::printf("Failed to get number of cards\n");
		return;
	}

	simdjson::padded_string pjson(reinterpret_cast<const char*>(buffer.data()), buffer.size());
	simdjson::ondemand::parser parser;
	auto doc = parser.iterate(pjson).value_unsafe();

	std::int64_t post_count = doc["post_count"].get_int64().value_unsafe();
	std::string user_name = std::string(doc["name"].get_string().value_unsafe());

	const int chunk_size = 50;
	int num_requests = static_cast<int>((post_count + chunk_size - 1) / chunk_size);
	if(num_requests <= 0) num_requests = 1;

	std::vector<file_data> vids;
	std::vector<file_data> imgs;

	vids.reserve(static_cast<size_t>(std::min<std::int64_t>(post_count, 1024)));
	imgs.reserve(static_cast<size_t>(std::min<std::int64_t>(post_count * 2, 2048)));

	int abs_num_img = 0;
	int abs_num_vid = 0;

	const std::string base_url = "https://" + domain;

	for(int i = 0; i < num_requests; ++i)
	{
		std::string api_url = base_url + "/api/v1/" + service + "/user/" + userid + "/posts";
		if(i != 0) api_url += "?o=" + std::to_string(i * chunk_size);

		auto start_time = std::chrono::high_resolution_clock::now();

		buffer.clear();
		if(!client.get_buffer(api_url, buffer))
		{
			std::printf("Failed to get api_url\n");
			return;
		}

		simdjson::padded_string page_json(reinterpret_cast<const char*>(buffer.data()), buffer.size());
		simdjson::ondemand::parser page_parser;
		auto posts_arr = page_parser.iterate(page_json).value_unsafe();

		int num_img = 0;
		int num_vid = 0;

		for(auto post : posts_arr.get_array().value_unsafe())
		{
			auto pobj = post.get_object().value_unsafe();
			std::string published = std::string(pobj["published"].get_string().value_unsafe());

			for(auto attachment : pobj["attachments"].get_array().value_unsafe())
			{
				auto aobj = attachment.get_object().value_unsafe();
				std::string name = std::string(aobj["name"].get_string().value_unsafe());
				std::string path = std::string(aobj["path"].get_string().value_unsafe());
				if(path.empty()) continue;

				file_data fd;
				fd.date = published;
				fd.name = std::move(name);
				fd.url = base_url + path;

				if(utils::is_img(fd.name))
				{
					++num_img;
					++abs_num_img;
					imgs.emplace_back(std::move(fd));
				}
				else
				{
					++num_vid;
					++abs_num_vid;
					fd.size = client.get_size(fd.url);
					vids.emplace_back(std::move(fd));
				}
			}
		}

		auto elapsed_time = std::chrono::high_resolution_clock::now() - start_time;
		double seconds = std::chrono::duration_cast<std::chrono::duration<double>>(elapsed_time).count();

		std::printf("%s\n\timg: [%d-%d] vid: [%d-%d] >> %.5f s\n", api_url.c_str(), num_img, abs_num_img, num_vid, abs_num_vid, seconds);
	}

	std::sort(vids.begin(), vids.end(), [](const file_data& a, const file_data& b) { return a.size < b.size; });
	std::sort(imgs.begin(), imgs.end(), [](const file_data& a, const file_data& b) { return a.date > b.date; });

	std::string filename = user_name + "_" + utils::random_str<std::string>(5) + ".txt";
	std::ofstream ofs(filename, std::ios::out | std::ios::binary);
	if(!ofs)
	{
		std::printf("Failed to open output file: %s\n", filename.c_str());
		return;
	}

	for(const auto& s : vids)
		ofs << s.url << " | " << s.name << " | " << s.size << " | " << utils::format_size(s.size) << " | " << s.date << '\n';

	ofs << '\n';

	for(const auto& s : imgs)
		ofs << s.url << " | " << s.name << " | " << s.date << '\n';
}

int main(int argc, char** argv)
{
	if(argc < 2)
	{
		std::printf("Usage: %s <url>\n", argv[0]);
		return 1;
	}

	mode_1(argv[1]);
	return 0;
}