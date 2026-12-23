def notify(status){
	emailext (
		body: '$DEFAULT_CONTENT',
		recipientProviders: [
			[$class: 'CulpritsRecipientProvider'],
			[$class: 'DevelopersRecipientProvider'],
			[$class: 'RequesterRecipientProvider']
		],
		replyTo: '$DEFAULT_REPLYTO',
		subject: '$DEFAULT_SUBJECT',
		to: '$DEFAULT_RECIPIENTS'
	)
}

@NonCPS
def killall_jobs() {
	def jobname = env.JOB_NAME
	def buildnum = env.BUILD_NUMBER.toInteger()
	def job = Jenkins.instance.getItemByFullName(jobname)

	for (build in job.builds) {
		if (!build.isBuilding()) { continue; }
		if (buildnum == build.getNumber().toInteger()) { continue; println "equals" }
		if (buildnum < build.getNumber().toInteger()) { continue; println "newer" }

		echo "Kill task = ${build}"

		build.doStop();
	}

	echo "Done killing"
}

def buildStep(os, flags, suffix) {
	def target = os + suffix
	def dockerImage = "amigadev/crosstools:${os}"
	def fixed_job_name = env.JOB_NAME.replace('%2F','/')

	try {
		stage("Build ${target}") {
			def image = docker.image(dockerImage)
			image.pull()
			image.inside("--entrypoint='' -e HOME=/tmp") {
				checkout scm
				dir("build/${target}") {
					deleteDir()
				}
				sh "platforms/jenkins-build.sh ${os} build/${target} ${flags}"

				dir("build/${target}") {
					def archive_date = sh (
						script: 'date +"-%Y%m%d-%H%M"',
						returnStdout: true
					).trim()
					def release_type = ("${fixed_job_name}-").replace('/','-').replace('MilkyTracker-','').replace('master-','');
					if (env.TAG_NAME) {
						archive_date = '';
					}
					def archive = "milkytracker-${release_type}${target}${archive_date}.lha"
					dir("milkytracker") {
						sh "unzip -q ../*.zip"
						sh "mv milkytracker-* MilkyTracker"
						sh "cp ../../../resources/packaging/amigaos/milkytracker_dir.info ./MilkyTracker.info"

						sh "lha -c '../${archive}' *"
					}

					if (!env.CHANGE_ID) {
						def releaseTag = env.TAG_NAME ?: (env.BRANCH_NAME == 'master' ? 'nightly' : 'develop')
						def prerelease = env.TAG_NAME ? '' : '--pre-release'
						// Parallel jobs may reach the same release concurrently.
						sh returnStatus: true, script: "github-release release --user amigaports --repo milkytracker --tag '${releaseTag}' --name 'milkytracker ${releaseTag}' --description '${releaseTag} releases' ${prerelease}"
						sh "github-release upload --user amigaports --repo milkytracker --tag '${releaseTag}' --name '${archive}' --file '${archive}' --replace"
					}
					archiveArtifacts artifacts: archive
					stash includes: archive, name: target
				}

				if (!env.CHANGE_ID) {
					sh "mkdir -p publishing/deploy/milkytracker/${target}/"

					sh "echo '${env.BUILD_NUMBER}|${env.BUILD_URL}' > publishing/deploy/milkytracker/${target}/BUILD"

					sh "cp -fvr build/${target}/src/tracker/milkytracker publishing/deploy/milkytracker/${target}/"
				}
			}
		}
	} catch(err) {
		currentBuild.result = 'FAILURE'
		notify("Build Failed: ${fixed_job_name} #${env.BUILD_NUMBER} Target: ${os} DockerImage: ${dockerImage}");
		throw err;
	}
}

node('master') {
	killall_jobs();

	properties([pipelineTriggers([githubPush()])])
	checkout scm

	def branches = [:]
	def project = readJSON file: "JenkinsEnv.json", returnPojo: true

	project.builds.each { v ->
		def target = v.DockerTag + v.ReleaseSuffix
		if (branches.containsKey(target)) {
			error "Duplicate build target ${target} in JenkinsEnv.json"
		}
		// Some images only ship for one host architecture. Keep the
		// multi-architecture cross builds eligible for any worker.
		def agentLabel = v.get('AgentLabel') ?: ''
		branches[target] = {
			node(agentLabel) {
				buildStep(v.DockerTag, v.BuildParam, v.ReleaseSuffix)
			}
		}
	}

	parallel branches

	stage("Publishing") {
		dir("publishing/deploy/milkytracker") {
			deleteDir()
			project.builds.each { build ->
				unstash(build.DockerTag + build.ReleaseSuffix)
			}
		}

		if (env.TAG_NAME) {
			sh "echo $TAG_NAME > ./publishing/deploy/STABLE"
			sh "ssh $DEPLOYHOST mkdir -p public_html/downloads/releases/milkytracker/$TAG_NAME"
			sh "scp -r ./publishing/deploy/milkytracker/* $DEPLOYHOST:~/public_html/downloads/releases/milkytracker/$TAG_NAME/"
			sh "scp ./publishing/deploy/STABLE $DEPLOYHOST:~/public_html/downloads/releases/milkytracker/"
		} else if (env.BRANCH_NAME.equals('master')) {
			sh "date +'%Y-%m-%d %H:%M:%S' > publishing/deploy/BUILDTIME"
			sh "ssh $DEPLOYHOST mkdir -p public_html/downloads/nightly/milkytracker/`date +'%Y'`/`date +'%m'`/`date +'%d'`/"
			sh "scp -r ./publishing/deploy/milkytracker/* $DEPLOYHOST:~/public_html/downloads/nightly/milkytracker/`date +'%Y'`/`date +'%m'`/`date +'%d'`/"
			sh "scp ./publishing/deploy/BUILDTIME $DEPLOYHOST:~/public_html/downloads/nightly/milkytracker/"
		}
	}
}
